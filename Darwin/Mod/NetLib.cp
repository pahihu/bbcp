MODULE DarwinNetLib ["libc"];
(* BSD sockets for the original CommTCP__Lin, with the Apple ARM64 (LP64) layouts:
   sockaddr_in has sin_len, addrinfo has canonname before addr, struct timeval
   is 16 bytes. Constants are Darwin's, not Linux's. *)
IMPORT SYSTEM;

CONST
	INVALID_SOCKET* = -1; SOCKET_ERROR* = -1;
	INADDR_NONE* = -1; INADDR_ANY* = 0;
	PF_INET* = 2; SOCK_STREAM* = 1; IPPROTO_TCP* = 6;
	SOL_SOCKET* = 0FFFFH; SO_REUSEADDR* = {2}; SO_NOSIGPIPE* = {1, 5, 12};	(* 1022H *)
	MSG_NOSIGNAL* = {};	(* not available on Darwin: SO_NOSIGPIPE is set on every socket *)

	EAI_AGAIN* = 2; EAI_BADFLAGS* = 3; EAI_FAIL* = 4; EAI_FAMILY* = 5; EAI_MEMORY* = 6;
	EAI_NONAME* = 8; EAI_SERVICE* = 9; EAI_SOCKTYPE* = 10; EAI_SYSTEM* = 11; EAI_OVERFLOW* = 14;

	EINTR* = 4; EBADF* = 9; EACCES* = 13; EFAULT* = 14; EINVAL* = 22; ENFILE* = 23; EMFILE* = 24;
	EPIPE* = 32; EAGAIN* = 35; EINPROGRESS* = 36; EALREADY* = 37; ENOTSOCK* = 38;
	EDESTADDRREQ* = 39; EMSGSIZE* = 40; ENOPROTOOPT* = 42; EPROTONOSUPPORT* = 43;
	EAFNOSUPPORT* = 47; EADDRINUSE* = 48; EADDRNOTAVAIL* = 49; ENETDOWN* = 50;
	ENETUNREACH* = 51; ECONNRESET* = 54; ENOBUFS* = 55; EISCONN* = 56; ENOTCONN* = 57;
	ETIMEDOUT* = 60; ECONNREFUSED* = 61; EHOSTDOWN* = 64; EHOSTUNREACH* = 65;

TYPE
	PtrVoid* = SYSTEM.ADDRESS;
	int* = INTEGER;
	intFlags* = SET;
	size_t* = LONGINT;
	ssize_t* = LONGINT;
	socklen_t* = INTEGER;
	SOCKET* = int;
	PtrSTR* = POINTER [untagged] TO ARRAY [untagged] OF SHORTCHAR;

	in_addr* = RECORD [untagged]
		S_un*: RECORD [untagged] S_addr*: INTEGER END
	END;

	sockaddr_in* = RECORD [untagged]
		sin_len*, sin_family*: SHORTCHAR;
		sin_port*: SHORTINT;
		sin_addr*: in_addr;
		sin_zero*: ARRAY [untagged] 8 OF SHORTCHAR
	END;
	Ptrsockaddr_in* = POINTER [untagged] TO sockaddr_in;

	sockaddr_storage* = RECORD [untagged]	(* 128 bytes *)
		ss_len*, ss_family*: SHORTCHAR;
		ss_port*: SHORTINT;
		ss_addr*: in_addr;
		ss_pad: ARRAY [untagged] 120 OF SHORTCHAR
	END;

	Ptraddrinfo* = POINTER [untagged] TO addrinfo;
	addrinfo* = RECORD [untagged]
		ai_flags*: intFlags;
		ai_family*, ai_socktype*, ai_protocol*: int;
		ai_addrlen*: socklen_t;
		alignPad: INTEGER;	(* LP64: canonname is 8-byte aligned *)
		ai_canonname*: PtrSTR;	(* Darwin: before ai_addr *)
		ai_addr*: Ptrsockaddr_in;
		ai_next*: Ptraddrinfo
	END;

	timeval* = RECORD [untagged]
		tv_sec*: LONGINT;
		tv_usec*: INTEGER;
		pad: INTEGER
	END;

	fd_set* = ARRAY [untagged] 32 OF SET;	(* FD_SETSIZE 1024, 32-bit words *)

PROCEDURE [ccall] __error* (): SYSTEM.ADDRESS;
PROCEDURE [ccall] close* (fd: int): int;
PROCEDURE [ccall] socket* ["socket"] (domain, type, protocol: int): SOCKET;
PROCEDURE [ccall] accept* ["accept"] (s: SOCKET; VAR addr: sockaddr_storage; VAR addrlen: socklen_t): SOCKET;
PROCEDURE [ccall] bind* (s: SOCKET; VAR name: sockaddr_in; namelen: socklen_t): int;
PROCEDURE [ccall] connect* (s: SOCKET; VAR name: sockaddr_in; namelen: socklen_t): int;
PROCEDURE [ccall] getsockname* (s: SOCKET; VAR name: sockaddr_in; VAR namelen: socklen_t): int;
PROCEDURE [ccall] listen* (s: SOCKET; backlog: int): int;
PROCEDURE [ccall] recv* (s: SOCKET; buf: PtrVoid; len: size_t; flags: intFlags): ssize_t;
PROCEDURE [ccall] send* (s: SOCKET; msg: PtrVoid; len: size_t; flags: intFlags): ssize_t;
PROCEDURE [ccall] setsockopt* (s: SOCKET; level: int; optname: intFlags; optval: PtrVoid; optlen: socklen_t): int;
PROCEDURE [ccall] inet_addr* (IN cp: ARRAY [untagged] OF SHORTCHAR): INTEGER;
PROCEDURE [ccall] select* (nfds: INTEGER; VAR [nil] readfds: fd_set; VAR [nil] writefds: fd_set;
	VAR [nil] exceptfds: fd_set; VAR timeout: timeval): int;
PROCEDURE [ccall] getaddrinfo* (IN hostname: ARRAY [untagged] OF SHORTCHAR; servname: SYSTEM.ADDRESS;
	VAR [nil] hints: addrinfo; VAR res: Ptraddrinfo): int;
PROCEDURE [ccall] freeaddrinfo* (ai: Ptraddrinfo);

END DarwinNetLib.
