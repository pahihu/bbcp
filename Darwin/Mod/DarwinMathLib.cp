MODULE DarwinMathLib ["libm"];

	PROCEDURE [ccall] Sqrt* ["sqrt"] (x: REAL): REAL;
	PROCEDURE [ccall] Exp* ["exp"] (x: REAL): REAL;
	PROCEDURE [ccall] Ln* ["log"] (x: REAL): REAL;
	PROCEDURE [ccall] Log* ["log10"] (x: REAL): REAL;
	PROCEDURE [ccall] Power* ["pow"] (x, y: REAL): REAL;
	PROCEDURE [ccall] Sin* ["sin"] (x: REAL): REAL;
	PROCEDURE [ccall] Cos* ["cos"] (x: REAL): REAL;
	PROCEDURE [ccall] Tan* ["tan"] (x: REAL): REAL;
	PROCEDURE [ccall] ArcSin* ["asin"] (x: REAL): REAL;
	PROCEDURE [ccall] ArcCos* ["acos"] (x: REAL): REAL;
	PROCEDURE [ccall] ArcTan* ["atan"] (x: REAL): REAL;
	PROCEDURE [ccall] ArcTan2* ["atan2"] (y, x: REAL): REAL;
	PROCEDURE [ccall] Sinh* ["sinh"] (x: REAL): REAL;
	PROCEDURE [ccall] Cosh* ["cosh"] (x: REAL): REAL;
	PROCEDURE [ccall] Tanh* ["tanh"] (x: REAL): REAL;
	PROCEDURE [ccall] ArcSinh* ["asinh"] (x: REAL): REAL;
	PROCEDURE [ccall] ArcCosh* ["acosh"] (x: REAL): REAL;
	PROCEDURE [ccall] ArcTanh* ["atanh"] (x: REAL): REAL;
	PROCEDURE [ccall] Floor* ["floor"] (x: REAL): REAL;
	PROCEDURE [ccall] Ceiling* ["ceil"] (x: REAL): REAL;
	PROCEDURE [ccall] Trunc* ["trunc"] (x: REAL): REAL;
	PROCEDURE [ccall] CopySign* ["copysign"] (x, y: REAL): REAL;
	PROCEDURE [ccall] Split* ["frexp"] (x: REAL; VAR e: INTEGER): REAL;
	PROCEDURE [ccall] Scale* ["ldexp"] (x: REAL; e: INTEGER): REAL;
END DarwinMathLib.
