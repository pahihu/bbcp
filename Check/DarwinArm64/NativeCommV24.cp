MODULE NativeCommV24;
(* Original CommV24 over a pseudo-terminal: the master end plays the serial device. *)
IMPORT SYSTEM, Kernel, CommV24, Pty := NativeCommPty, StdLog := DevCompilerLog;

	PROCEDURE Check (cond: BOOLEAN; n: INTEGER);
	BEGIN
		IF ~cond THEN StdLog.String("FAILED check "); StdLog.Int(n); StdLog.Ln; HALT(100) END
	END Check;

	PROCEDURE Run*;
		VAR master, i, n: INTEGER; name: ARRAY 128 OF CHAR; p: Pty.PtrSTR;
			c, c2: CommV24.Connection; buf: ARRAY 16 OF BYTE; x: BYTE; w: LONGINT;
			bits: ARRAY 8 OF BYTE;
	BEGIN
		Kernel.LoadMod("CommV24__Lin");
		master := Pty.posix_openpt(2 (* O_RDWR *) + 20000H (* O_NOCTTY *));
		Check(master >= 0, 1);
		Check((Pty.grantpt(master) = 0) & (Pty.unlockpt(master) = 0), 2);
		p := Pty.ptsname(master); Check(p # NIL, 3);
		i := 0; WHILE (p[i] # 0X) & (i < LEN(name) - 1) DO name[i] := p[i]; INC(i) END; name[i] := 0X;
		Check(name[0] = "/", 4);
		(* the slave is opened as a serial port: 9600 8N1, non-blocking *)
		CommV24.Open(name, 9600, {CommV24.nonblocking}, c);
		Check(c # NIL, 5);
		Check(CommV24.IsConnected(c), 6);
		Check(CommV24.Available(c) = 0, 7);
		(* device -> program *)
		bits[0] := 1; bits[1] := 2; bits[2] := -1; bits[3] := 127;
		w := Pty.write(master, SYSTEM.ADR(bits), 4); Check(w = 4, 8);
		i := 0; WHILE (CommV24.Available(c) < 4) & (i < 20000000) DO INC(i) END;
		Check(CommV24.Available(c) = 4, 9);
		CommV24.ReceiveByte(c, x); Check(x = 1, 10);
		CommV24.ReceiveBytes(c, buf, 0, 3);
		Check((buf[0] = 2) & (buf[1] = -1) & (buf[2] = 127), 11);
		Check(CommV24.Available(c) = 0, 12);
		(* program -> device *)
		CommV24.SendByte(c, 65);
		bits[0] := 66; bits[1] := 67; CommV24.SendBytes(c, bits, 0, 2);
		Check(CommV24.isLastSendDone, 13);
		n := 0; i := 0;
		WHILE (n < 3) & (i < 20000000) DO
			w := Pty.read(master, SYSTEM.ADR(buf) + n, 3 - n); IF w > 0 THEN INC(n, SHORT(w)) END; INC(i)
		END;
		Check((n = 3) & (buf[0] = 65) & (buf[1] = 66) & (buf[2] = 67), 14);
		(* modem lines exist on the device; only reading them must work or fail cleanly *)
		CommV24.SetBreak(c, FALSE);
		CommV24.Close(c);
		Check(~CommV24.IsConnected(c), 15);
		(* a missing device is reported as NIL *)
		CommV24.Open("/dev/no-such-serial-device", 9600, {}, c2);
		Check(c2 = NIL, 16);
		Check(Pty.close(master) = 0, 17);
		c := NIL; Kernel.Collect; Kernel.Collect;
		StdLog.String("NativeCommV24 OK"); StdLog.Ln
	END Run;

END NativeCommV24.
