MODULE DarwinSerialLib ["libc"];
(* termios and file I/O for the original CommV24__Lin, with the Darwin LP64
   layouts: tcflag_t and speed_t are 8 bytes, c_cc has 20 entries, and the
   Bnnn speed constants are the baud rates themselves. open() is variadic only
   for its optional mode; it is declared here with its two fixed arguments. *)
IMPORT SYSTEM;

CONST
	NAME_MAX* = 255;
	O_RDWR* = {1}; O_NONBLOCK* = {2}; O_NOCTTY* = {17};

	B0* = 0; B50* = 50; B75* = 75; B110* = 110; B134* = 134; B150* = 150; B200* = 200;
	B300* = 300; B600* = 600; B1200* = 1200; B1800* = 1800; B2400* = 2400; B4800* = 4800;
	B9600* = 9600; B19200* = 19200; B38400* = 38400; B57600* = 57600; B115200* = 115200;
	B230400* = 230400;

	TCSANOW* = 0; TCSADRAIN* = 1; TCSAFLUSH* = 2;
	TCIFLUSH* = 1; TCOFLUSH* = 2; TCIOFLUSH* = 3;

	IGNBRK* = 1; BRKINT* = 2; IGNPAR* = 4; PARMRK* = 8; INPCK* = 10H; ISTRIP* = 20H;
	INLCR* = 40H; IGNCR* = 80H; ICRNL* = 100H; IXON* = 200H; IXOFF* = 400H; IXANY* = 800H;
	CSIZE* = 300H; CS5* = 0; CS6* = 100H; CS7* = 200H; CS8* = 300H; CSTOPB* = 400H;
	CREAD* = 800H; PARENB* = 1000H; PARODD* = 2000H; HUPCL* = 4000H; CLOCAL* = 8000H;
	NCCS* = 20;

TYPE
	PtrVoid* = SYSTEM.ADDRESS;
	int* = INTEGER;
	intFlags* = SET;
	size_t* = LONGINT;
	ssize_t* = LONGINT;
	tcflag_t* = LONGINT;
	speed_t* = LONGINT;

	termios* = RECORD [untagged]
		c_iflag*, c_oflag*, c_cflag*, c_lflag*: tcflag_t;
		c_cc*: ARRAY [untagged] NCCS OF SHORTCHAR;
		alignPad: INTEGER;
		c_ispeed*, c_ospeed*: speed_t
	END;	(* 72 bytes *)

PROCEDURE [ccall] open* (IN path: ARRAY [untagged] OF SHORTCHAR; flags: intFlags): int;
PROCEDURE [ccall] close* (fd: int): int;
PROCEDURE [ccall] read* (fd: int; buf: PtrVoid; n: size_t): ssize_t;
PROCEDURE [ccall] write* (fd: int; buf: PtrVoid; n: size_t): ssize_t;
PROCEDURE [ccall] tcgetattr* (fd: int; VAR tp: termios): int;
PROCEDURE [ccall] tcsetattr* (fd: int; action: int; VAR tp: termios): int;
PROCEDURE [ccall] cfsetispeed* (VAR tp: termios; speed: speed_t): int;
PROCEDURE [ccall] cfsetospeed* (VAR tp: termios; speed: speed_t): int;
PROCEDURE [ccall] tcflush* (fd: int; action: int): int;
END DarwinSerialLib.
