MODULE DarwinNetExt;
IMPORT SYSTEM, Lib := DarwinNetLib;

PROCEDURE NoSigPipe (s: Lib.SOCKET);
	VAR on, res: INTEGER;
BEGIN
	on := 1;
	res := Lib.setsockopt(s, Lib.SOL_SOCKET, Lib.SO_NOSIGPIPE, SYSTEM.ADR(on), SIZE(INTEGER))
END NoSigPipe;

PROCEDURE socket* (domain, type, protocol: Lib.int): Lib.SOCKET;
	VAR s: Lib.SOCKET;
BEGIN
	s := Lib.socket(domain, type, protocol);
	IF s # Lib.INVALID_SOCKET THEN NoSigPipe(s) END;
	RETURN s
END socket;

PROCEDURE accept* (s: Lib.SOCKET; VAR addr: Lib.sockaddr_storage; VAR addrlen: Lib.socklen_t): Lib.SOCKET;
	VAR r: Lib.SOCKET;
BEGIN
	r := Lib.accept(s, addr, addrlen);
	IF r # Lib.INVALID_SOCKET THEN NoSigPipe(r) END;
	RETURN r
END accept;

PROCEDURE htons* (x: INTEGER): SHORTINT;
	VAR n, r: INTEGER;
BEGIN
	n := x MOD 65536; r := (n MOD 256) * 256 + n DIV 256;
	IF r >= 32768 THEN r := r - 65536 END;
	RETURN SHORT(r)
END htons;

PROCEDURE InitIn* (VAR a: Lib.sockaddr_in);
	VAR i: INTEGER;
BEGIN
	a.sin_len := SHORT(CHR(16)); a.sin_family := SHORT(CHR(Lib.PF_INET));
	a.sin_port := 0; a.sin_addr.S_un.S_addr := 0;
	FOR i := 0 TO 7 DO a.sin_zero[i] := 0X END
END InitIn;

PROCEDURE StorageToIn* (IN s: Lib.sockaddr_storage; VAR a: Lib.sockaddr_in);
BEGIN
	InitIn(a); a.sin_len := s.ss_len; a.sin_family := s.ss_family;
	a.sin_port := s.ss_port; a.sin_addr := s.ss_addr
END StorageToIn;

END DarwinNetExt.
