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

	(* WM_KEYDOWN/WM_SYSKEYDOWN pass LPARAM to WmKeydown as INTEGER.
	   Keep the full 32-bit flags, including context bit 29 (Alt). *)
	PROCEDURE KeyFlags (messageParam: A.LPARAM): SET;
		VAR lParam: INTEGER;
	BEGIN
		lParam := SHORT(messageParam);
		RETURN BITS(lParam)
	END KeyFlags;

	PROCEDURE CheckKeyFlags;
		VAR flags: SET;
	BEGIN
		flags := KeyFlags(20210001H); (* Alt+F, scan code 21H *)
		ASSERT(flags = {0, 16, 21, 29}, 109);
		flags := KeyFlags(00210001H); (* same key without Alt *)
		ASSERT(flags = {0, 16, 21}, 110);
		flags := KeyFlags(614D0002H); (* repeated extended Alt+Right *)
		ASSERT(flags = {1, 16, 18, 19, 22, 24, 29, 30}, 111)
	END CheckKeyFlags;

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
		CheckKeyFlags;
		StdLog.String("Windows amd64 ABI checks passed"); StdLog.Ln
	END Run;

END WinAmd64Check.
