MODULE AbiMath ["libm.so.6"];

	PROCEDURE [ccall] sinf* (x: SHORTREAL): SHORTREAL;
	PROCEDURE [ccall] sin* (x: REAL): REAL;
	PROCEDURE [ccall] bbcp_missing_symbol*;

END AbiMath.
