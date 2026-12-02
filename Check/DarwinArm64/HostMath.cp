MODULE HostMath ["libm"];
	PROCEDURE [ccall] Root* ["sqrt"] (value: REAL): REAL;
	PROCEDURE [ccall] Split* ["frexp"] (value: REAL; VAR exponent: INTEGER): REAL;
END HostMath.
