MODULE NativeCommTCP;
(* Loopback regression for the original CommStreams/CommTCP with Darwin sockets. *)
IMPORT Kernel, CommStreams, CommTCP, Strings, StdLog := DevCompilerLog;

	PROCEDURE Check (cond: BOOLEAN; n: INTEGER);
	BEGIN
		IF ~cond THEN StdLog.String("FAILED check "); StdLog.Int(n); StdLog.Ln; HALT(100) END
	END Check;

	PROCEDURE Port (adr: CommStreams.Adr): INTEGER;
		(* the listener reports "port" or "ip:port" *)
		VAR i, j, port, res: INTEGER; s: ARRAY 16 OF CHAR;
	BEGIN
		i := 0; j := 0;
		WHILE adr[i] # 0X DO IF adr[i] = ":" THEN j := i + 1 END; INC(i) END;
		i := 0; WHILE (adr[j] # 0X) & (i < LEN(s) - 1) DO s[i] := adr[j]; INC(i); INC(j) END;
		s[i] := 0X; port := 0; Strings.StringToInt(s, port, res);
		Check(res = 0, 59);
		RETURN port
	END Port;

	PROCEDURE WriteAll (s: CommStreams.Stream; IN x: ARRAY OF BYTE; len: INTEGER);
		VAR beg, n, spin: INTEGER;
	BEGIN
		beg := 0; spin := 0;
		WHILE (beg < len) & (spin < 5000000) DO
			s.WriteBytes(x, beg, len - beg, n); INC(beg, n); INC(spin)
		END;
		Check(beg = len, 60)
	END WriteAll;

	PROCEDURE ReadAll (s: CommStreams.Stream; VAR x: ARRAY OF BYTE; len: INTEGER);
		VAR beg, n, spin: INTEGER;
	BEGIN
		beg := 0; spin := 0;
		WHILE (beg < len) & (spin < 5000000) DO
			s.ReadBytes(x, beg, len - beg, n); INC(beg, n); INC(spin)
		END;
		Check(beg = len, 61)
	END ReadAll;

	PROCEDURE Accept (l: CommStreams.Listener; OUT s: CommStreams.Stream);
		VAR spin: INTEGER;
	BEGIN
		s := NIL; spin := 0;
		WHILE (s = NIL) & (spin < 5000000) DO l.Accept(s); INC(spin) END;
		Check(s # NIL, 62)
	END Accept;

	PROCEDURE Exchange (l: CommStreams.Listener; host: ARRAY OF CHAR);
		VAR c, a: CommStreams.Stream; res, port, i: INTEGER;
			target: ARRAY 64 OF CHAR; ps: ARRAY 16 OF CHAR;
			out, in: ARRAY 40000 OF BYTE; ok: BOOLEAN;
	BEGIN
		port := Port(l.LocalAdr());
		Check(port > 0, 63);
		Strings.IntToString(port, ps); target := host + ":" + ps;
		CommStreams.NewStream("CommTCP", "", target, c, res);
		Check((res = CommStreams.done) & (c # NIL), 64);
		Accept(l, a);
		Check(a.IsConnected(), 65);
		(* client -> server, larger than a socket buffer to exercise partial writes *)
		FOR i := 0 TO LEN(out) - 1 DO out[i] := SHORT(SHORT(i * 7 MOD 251 - 125)) END;
		FOR i := 0 TO 39999 DO in[i] := 0 END;
		WriteAll(c, out, 5000); ReadAll(a, in, 5000);
		ok := TRUE; FOR i := 0 TO 4999 DO ok := ok & (in[i] = out[i]) END;
		Check(ok, 66);
		(* and back *)
		WriteAll(a, out, 30000); ReadAll(c, in, 30000);
		ok := TRUE; FOR i := 0 TO 29999 DO ok := ok & (in[i] = out[i]) END;
		Check(ok, 67);
		Check(a.RemoteAdr()$ # "", 68);
		(* orderly close by the peer is visible *)
		c.Close;
		i := 0; WHILE a.IsConnected() & (i < 2000000) DO INC(i) END;
		Check(~a.IsConnected(), 69);
		a.Close
	END Exchange;

	PROCEDURE Run*;
		VAR l, l2: CommStreams.Listener; s: CommStreams.Stream; res: INTEGER; port: INTEGER;
			adr: ARRAY 32 OF CHAR; ps: ARRAY 16 OF CHAR;
	BEGIN
		(* CommTCP loads its driver by Dialog.platform; the headless starter has none *)
		Kernel.LoadMod("CommTCP__Lin");
		CommStreams.NewListener("CommTCP", "0", l, res);
		Check((res = CommStreams.done) & (l # NIL), 1);
		Exchange(l, "127.0.0.1");
		Exchange(l, "localhost");
		(* address in use *)
		port := Port(l.LocalAdr()); Strings.IntToString(port, ps); adr := ps$;
		CommStreams.NewListener("CommTCP", adr, l2, res);
		Check(res = CommStreams.localAdrInUse, 2);
		(* malformed addresses *)
		CommStreams.NewListener("CommTCP", "12x", l2, res);
		Check(res = CommStreams.invalidLocalAdr, 3);
		CommStreams.NewListener("CommTCP", "-5", l2, res);
		Check(res = CommStreams.invalidLocalAdr, 4);
		CommStreams.NewStream("CommTCP", "", "127.0.0.1:1x", s, res);
		Check(res = CommStreams.invalidRemoteAdr, 5);
		CommStreams.NewStream("CommTCP", "", "no-such-host.invalid:80", s, res);
		Check(res = CommStreams.invalidRemoteAdr, 6);
		CommStreams.NewStream("Nope", "", "127.0.0.1:80", s, res);
		Check(res = CommStreams.noSuchProtocol, 7);
		(* connection refused is reported through IsConnected *)
		l.Close; l := NIL;
		CommStreams.NewStream("CommTCP", "", "127.0.0.1:" + ps, s, res);
		IF s # NIL THEN
			res := 0; WHILE s.IsConnected() & (res < 2000000) DO INC(res) END;
			Check(~s.IsConnected(), 8)
		END;
		s := NIL; l2 := NIL;
		Kernel.Collect; Kernel.Collect;
		StdLog.String("NativeCommTCP OK"); StdLog.Ln
	END Run;

END NativeCommTCP.
