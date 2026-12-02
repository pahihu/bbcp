MODULE WinAmd64Check;

	IMPORT SYSTEM, Kernel, A := WinApi, StdLog;

	TYPE
		ProcessId = PROCEDURE [ms64] (): INTEGER;
		WindowCallback = PROCEDURE [ms64] (wnd: A.HWND; msg: INTEGER; w: A.WPARAM; l: A.LPARAM): A.LRESULT;

	PROCEDURE [ms64] WindowProc (wnd: A.HWND; msg: INTEGER; w: A.WPARAM; l: A.LPARAM): A.LRESULT;
	BEGIN
		ASSERT(wnd = A.GetDesktopWindow(), 100);
		ASSERT(msg = 400H, 101);
		RETURN w + l
	END WindowProc;

	PROCEDURE Run*;
		CONST high = 100000000L;
		VAR dll: A.HMODULE; proc: ProcessId; callback: WindowCallback; left, right, name: ARRAY 16 OF CHAR;
	BEGIN
		ASSERT(SIZE(SYSTEM.ADDRESS) = 8, 102);
		ASSERT(Kernel.processor = 12, 103);

		left := "Black"; right := "BLACK";
		ASSERT(A.CompareStringOrdinal(SYSTEM.ADR(left), -1, SYSTEM.ADR(right), -1, 1) = 2, 104);

		name := "kernel32.dll"; dll := A.GetModuleHandleW(SYSTEM.ADR(name));
		ASSERT(dll # 0, 105);
		proc := SYSTEM.VAL(ProcessId, A.GetProcAddress(dll, "GetCurrentProcessId"));
		ASSERT(proc # NIL, 106);
		ASSERT(proc() = A.GetCurrentProcessId(), 107);

		callback := WindowProc;
		ASSERT(A.CallWindowProcW(SYSTEM.VAL(A.FARPROC, callback), A.GetDesktopWindow(), 400H, high, 31) = high + 31, 108);
		StdLog.String("Windows amd64 ABI checks passed"); StdLog.Ln
	END Run;

END WinAmd64Check.
