MODULE DarwinSMathLib ["libm"];

	PROCEDURE [ccall] Sqrt* ["sqrtf"] (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] Exp* ["expf"] (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] Ln* ["logf"] (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] Log* ["log10f"] (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] Power* ["powf"] (x, y: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] Sin* ["sinf"] (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] Cos* ["cosf"] (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] Tan* ["tanf"] (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] ArcSin* ["asinf"] (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] ArcCos* ["acosf"] (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] ArcTan* ["atanf"] (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] ArcTan2* ["atan2f"] (y, x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] Sinh* ["sinhf"] (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] Cosh* ["coshf"] (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] Tanh* ["tanhf"] (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] ArcSinh* ["asinhf"] (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] ArcCosh* ["acoshf"] (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] ArcTanh* ["atanhf"] (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] Floor* ["floorf"] (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] Ceiling* ["ceilf"] (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] Trunc* ["truncf"] (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] CopySign* ["copysignf"] (x, y: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] Split* ["frexpf"] (x: SHORTREAL; VAR e: INTEGER): SHORTREAL;
	PROCEDURE [ccall] Scale* ["ldexpf"] (x: SHORTREAL; e: INTEGER): SHORTREAL;
END DarwinSMathLib.
