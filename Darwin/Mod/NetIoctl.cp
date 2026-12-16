MODULE DarwinNetIoctl ["bbcp-kernel"];
(* ioctl() is variadic; the runtime supplies one fixed pointer-argument
   prototype (foreign.c: bbcp_net_ioctl) for the Apple ARM64 ABI. *)
IMPORT SYSTEM;
CONST
	FIONBIO* = 8004667EH;	(* _IOW('f',126,int) *)
	FIONREAD* = 4004667FH;	(* _IOR('f',127,int) *)
	TIOCMGET* = 4004746AH;
	TIOCMSET* = 8004746DH;
	TIOCMBIS* = 8004746CH;
	TIOCMBIC* = 8004746BH;
	TIOCEXCL* = 2000740DH;
	TIOCNXCL* = 2000740EH;
	TIOCOUTQ* = 40047473H;
	TIOCSBRK* = 2000747BH;
	TIOCCBRK* = 2000747AH;
	TIOCM_LE* = {0}; TIOCM_DTR* = {1}; TIOCM_RTS* = {2}; TIOCM_ST* = {3}; TIOCM_SR* = {4};
	TIOCM_CTS* = {5}; TIOCM_CAR* = {6}; TIOCM_CD* = {6}; TIOCM_RNG* = {7}; TIOCM_RI* = {7}; TIOCM_DSR* = {8};
PROCEDURE [ccall] Ioctl* ["bbcp_net_ioctl"] (fd: INTEGER; request: INTEGER; arg: SYSTEM.ADDRESS): INTEGER;
END DarwinNetIoctl.
