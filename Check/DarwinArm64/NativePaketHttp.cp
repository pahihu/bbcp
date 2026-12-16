MODULE NativePaketHttp;
(* Drives the real LinInit startup, then downloads files with the original
   PaketHttp from an in-process HTTP server built on CommStreams/CommTCP.
   PaketHttp is a test copy whose fixed port 80 is replaced by testPort
   (export-paket-test.py); everything else is the original code. *)
IMPORT SYSTEM, Kernel, Services, Dialog, Files, Strings, CommStreams, Console, LinConsole;
VAR appConfigProcedure*: Kernel.Name;
  step: INTEGER;
  listener: CommStreams.Listener;
  conn: CommStreams.Stream;
  req: ARRAY 2048 OF BYTE; reqLen: INTEGER;
  resp: POINTER TO ARRAY OF BYTE; respPos, respLen: INTEGER;
  kind: INTEGER;	(* what the next request is answered with *)
  waited: INTEGER;
  fails: INTEGER;
TYPE Act = POINTER TO RECORD (Services.Action) END;

CONST big = 300000;

PROCEDURE Say (IN s: ARRAY OF CHAR);
BEGIN Console.WriteStr(s); Console.WriteLn END Say;

PROCEDURE Fail (IN s: ARRAY OF CHAR);
BEGIN INC(fails); Console.WriteStr("FAILED "); Say(s) END Fail;

PROCEDURE Get (IN url, name: ARRAY OF CHAR);
	VAR res: INTEGER;
BEGIN
	Dialog.Call("NativePaketHttpSteps.Get('" + url + "', '" + name + "')", "failed", res);
	IF res # 0 THEN Fail("download command") END
END Get;

PROCEDURE Pat (i: INTEGER): BYTE;
BEGIN RETURN SHORT(SHORT((i * 7 + i DIV 251) MOD 256 - 128)) END Pat;

PROCEDURE Append (VAR b: POINTER TO ARRAY OF BYTE; VAR n: INTEGER; IN s: ARRAY OF CHAR);
	VAR i: INTEGER;
BEGIN i := 0; WHILE s[i] # 0X DO b[n] := SHORT(SHORT(ORD(s[i]))); INC(n); INC(i) END END Append;

PROCEDURE Build (what: INTEGER);
	VAR n, i: INTEGER; num: ARRAY 16 OF CHAR; crlf: ARRAY 3 OF CHAR;
BEGIN
	crlf[0] := 0DX; crlf[1] := 0AX; crlf[2] := 0X;
	NEW(resp, big + 2000); n := 0;
	IF what = 1 THEN	(* Content-Length body larger than the client's single read *)
		Append(resp, n, "HTTP/1.1 200 OK"); Append(resp, n, crlf);
		Append(resp, n, "Content-Type: application/octet-stream"); Append(resp, n, crlf);
		Strings.IntToString(big, num);
		Append(resp, n, "Content-Length: "); Append(resp, n, num); Append(resp, n, crlf); Append(resp, n, crlf);
		FOR i := 0 TO big - 1 DO resp[n] := Pat(i); INC(n) END
	ELSIF what = 2 THEN	(* chunked, one chunk *)
		Append(resp, n, "HTTP/1.1 200 OK"); Append(resp, n, crlf);
		Append(resp, n, "Transfer-Encoding: chunked"); Append(resp, n, crlf); Append(resp, n, crlf);
		Append(resp, n, "1F4"); Append(resp, n, crlf);
		FOR i := 0 TO 499 DO resp[n] := Pat(i); INC(n) END;
		Append(resp, n, crlf); Append(resp, n, "0"); Append(resp, n, crlf); Append(resp, n, crlf)
	ELSIF what = 3 THEN	(* not found *)
		Append(resp, n, "HTTP/1.1 404 Not Found"); Append(resp, n, crlf);
		Append(resp, n, "Content-Length: 0"); Append(resp, n, crlf); Append(resp, n, crlf)
	END;
	respLen := n; respPos := 0
END Build;

PROCEDURE Pump;
	VAR s: CommStreams.Stream; n: INTEGER;
BEGIN
	IF conn = NIL THEN
		listener.Accept(s);
		IF s # NIL THEN conn := s; reqLen := 0; resp := NIL END
	END;
	IF conn # NIL THEN
		IF resp = NIL THEN
			conn.ReadBytes(req, reqLen, LEN(req) - reqLen, n); INC(reqLen, n);
			IF (reqLen >= 4) & (req[reqLen - 4] = 13) & (req[reqLen - 3] = 10) & (req[reqLen - 2] = 13) & (req[reqLen - 1] = 10) THEN
				IF (req[0] # ORD("G")) OR (req[1] # ORD("E")) OR (req[2] # ORD("T")) OR (req[4] # ORD("/")) THEN Fail("request line") END;
				Build(kind)
			END
		END;
		IF (resp # NIL) & (respPos < respLen) THEN
			conn.WriteBytes(resp, respPos, respLen - respPos, n); INC(respPos, n)
		END;
		IF (resp # NIL) & (respPos = respLen) & (kind # 3) THEN
			(* keep the connection until the client closes, then recycle *)
			IF ~conn.IsConnected() THEN conn.Close; conn := NIL; resp := NIL END
		ELSIF (resp # NIL) & (respPos = respLen) THEN
			IF ~conn.IsConnected() THEN conn.Close; conn := NIL; resp := NIL END
		END
	END
END Pump;

PROCEDURE Check (IN name: ARRAY OF CHAR; len: INTEGER; chunked: BOOLEAN);
	VAR f: Files.File; r: Files.Reader; i, bad: INTEGER; x: BYTE;
BEGIN
	f := Files.dir.Old(Files.dir.This(""), name$, Files.shared);
	IF f = NIL THEN Fail(name); RETURN END;
	IF f.Length() # len THEN Fail("length"); Console.WriteStr("  got "); Say(name); f.Close; RETURN END;
	r := f.NewReader(NIL); bad := 0;
	FOR i := 0 TO len - 1 DO r.ReadByte(x); IF x # Pat(i) THEN INC(bad) END END;
	f.Close;
	IF bad # 0 THEN Fail("content") ELSE Console.WriteStr("OK "); Say(name) END
END Check;

PROCEDURE (a: Act) Do;
	VAR f: Files.File;
BEGIN
	Pump;
	INC(waited);
	IF step = 0 THEN
		kind := 1; Get("127.0.0.1/big.bin", "big.out"); step := 1; waited := 0
	ELSIF step = 1 THEN
		f := Files.dir.Old(Files.dir.This(""), "big.out", Files.shared);
		IF f # NIL THEN f.Close; Check("big.out", big, FALSE); kind := 2; step := 2; waited := 0;
			Get("127.0.0.1/chunk.bin", "chunk.out")
		ELSIF waited > 1500 THEN Fail("content-length download timed out"); step := 9 END
	ELSIF step = 2 THEN
		f := Files.dir.Old(Files.dir.This(""), "chunk.out", Files.shared);
		IF f # NIL THEN f.Close; Check("chunk.out", 500, TRUE); kind := 3; step := 3; waited := 0;
			Get("127.0.0.1/missing.bin", "missing.out")
		ELSIF waited > 1500 THEN Fail("chunked download timed out"); step := 3; kind := 3; waited := 0;
			Get("127.0.0.1/missing.bin", "missing.out") END
	ELSIF step = 3 THEN
		IF waited > 300 THEN
			f := Files.dir.Old(Files.dir.This(""), "missing.out", Files.shared);
			IF f # NIL THEN f.Close; Fail("404 produced a file") ELSE Say("OK 404 produces no file") END;
			step := 9
		END
	END;
	IF step = 9 THEN
		IF conn # NIL THEN conn.Close END; listener.Close;
		Kernel.Collect;
		IF fails = 0 THEN Say("== final OK") ELSE Say("== final FAILED") END;
		Kernel.Quit(0); RETURN
	END;
	Services.DoLater(a, Services.Ticks() + Services.resolution DIV 50)
END Do;

PROCEDURE Setup*;
	VAR a: Act; res, i, j, last: INTEGER; adr: CommStreams.Adr; s: ARRAY 16 OF CHAR;
BEGIN
	Dialog.Call("StdConfig.Setup", "failed", res);
	CommStreams.NewListener("CommTCP", "0", listener, res);
	IF (res # 0) OR (listener = NIL) THEN Fail("listener"); Kernel.Quit(1); RETURN END;
	(* the local address is "port" or "ip:port" *)
	adr := listener.LocalAdr(); i := 0; last := -1;
	WHILE adr[i] # 0X DO IF adr[i] = ":" THEN last := i END; INC(i) END;
	i := last + 1; j := 0;
	WHILE (adr[i] # 0X) & (j < LEN(s) - 1) DO s[j] := adr[i]; INC(i); INC(j) END;
	s[j] := 0X;
	Kernel.LoadMod("NativePaketHttpSteps");
	Dialog.Call("NativePaketHttpSteps.SetPort('" + s + "')", "failed", res);
	IF res # 0 THEN Fail("set port") END;
	NEW(a); step := 0; Services.DoLater(a, Services.Ticks() + 3 * Services.resolution)
END Setup;

BEGIN
	appConfigProcedure := "NativePaketHttp.Setup";
	Kernel.LoadMod("LinInit")
END NativePaketHttp.
