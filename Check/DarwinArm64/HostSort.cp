MODULE HostSort ["libSystem"];
	IMPORT SYSTEM;
	TYPE Compare* = PROCEDURE [ccall] (a,b: SYSTEM.PTR): INTEGER;
	PROCEDURE [ccall] Sort* ["qsort"] (arr: SYSTEM.PTR; num, size: SYSTEM.ADDRESS; cmp: Compare);
END HostSort.
