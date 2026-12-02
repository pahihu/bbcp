MODULE AbiLibc ["libc.so.6"];

	IMPORT SYSTEM;

	PROCEDURE [ccall] snprintf* (buffer, len: SYSTEM.ADDRESS;
		format: POINTER TO ARRAY [untagged] OF SHORTCHAR;
		a, b, c, d, e, f, g, h, i, j, k, l, m, n: REAL;
		p, q, r, s, t: INTEGER): INTEGER;

END AbiLibc.
