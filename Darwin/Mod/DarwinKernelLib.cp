MODULE DarwinKernelLib ["bbcp-kernel"];
	IMPORT SYSTEM;


	TYPE
		RootVisitor* = PROCEDURE [ccall] (candidate: LONGINT);
		TryHandler* = PROCEDURE [ccall] (a, b, c: SYSTEM.ADDRESS);
		TrapHandler* = PROCEDURE [ccall];

    PROCEDURE [ccall] FileOpen* ["bbcp_platform_file_open"] (addr: SYSTEM.ADDRESS; count,shared: INTEGER; VAR size: INTEGER): INTEGER;
    PROCEDURE [ccall] FileNew* ["bbcp_platform_file_new"] (addr: SYSTEM.ADDRESS; count: INTEGER; out: SYSTEM.ADDRESS; cap,anonymous: INTEGER): INTEGER;
    PROCEDURE [ccall] FileWrite* ["bbcp_platform_file_write"] (fd,pos: INTEGER; addr: SYSTEM.ADDRESS; count: INTEGER): INTEGER;
    PROCEDURE [ccall] FileSync* ["bbcp_platform_file_sync"] (fd: INTEGER): INTEGER;
    PROCEDURE [ccall] FileDelete* ["bbcp_platform_file_delete"] (addr: SYSTEM.ADDRESS; count: INTEGER): INTEGER;
    PROCEDURE [ccall] FileMove* ["bbcp_platform_file_move"] (a: SYSTEM.ADDRESS; ac: INTEGER; b: SYSTEM.ADDRESS; bc,ask: INTEGER): INTEGER;
    PROCEDURE [ccall] FileSame* ["bbcp_platform_file_same"] (a: SYSTEM.ADDRESS; ac: INTEGER; b: SYSTEM.ADDRESS; bc: INTEGER): INTEGER;
    PROCEDURE [ccall] DirOpen* ["bbcp_platform_dir_open"] (addr: SYSTEM.ADDRESS; count: INTEGER): SYSTEM.ADDRESS;
    PROCEDURE [ccall] DirNext* ["bbcp_platform_dir_next"] (handle,name: SYSTEM.ADDRESS; cap: INTEGER; info: SYSTEM.ADDRESS): INTEGER;
    PROCEDURE [ccall] DirClose* ["bbcp_platform_dir_close"] (handle: SYSTEM.ADDRESS);
    PROCEDURE [ccall] OpenRead* ["bbcp_platform_open_read"] (address: SYSTEM.ADDRESS; count: INTEGER; VAR size: INTEGER): INTEGER;
    PROCEDURE [ccall] ReadAt* ["bbcp_platform_read_at"] (fd,pos: INTEGER; address: SYSTEM.ADDRESS; count: INTEGER): INTEGER;
    PROCEDURE [ccall] CloseRead* ["bbcp_platform_close_read"] (fd: INTEGER);

    PROCEDURE [ccall] PageSize* ["bbcp_platform_page_size"] (): INTEGER;
    PROCEDURE [ccall] Map* ["bbcp_platform_map"] (size: SYSTEM.ADDRESS): SYSTEM.ADDRESS;
    PROCEDURE [ccall] Protect* ["bbcp_platform_protect"] (addr,size: SYSTEM.ADDRESS; executable: INTEGER): INTEGER;
    PROCEDURE [ccall] Unmap* ["bbcp_platform_unmap"] (addr,size: SYSTEM.ADDRESS; release: INTEGER): INTEGER;
    PROCEDURE [ccall] Readable* ["bbcp_platform_readable"] (from,to: SYSTEM.ADDRESS): INTEGER;
    PROCEDURE [ccall] Time* ["bbcp_platform_time"] (): LONGINT;
    PROCEDURE [ccall] LoadTime* ["bbcp_platform_load_time"] (address: SYSTEM.ADDRESS): INTEGER;
    PROCEDURE [ccall] String* ["bbcp_platform_string"] (address: SYSTEM.ADDRESS; count: INTEGER);
    PROCEDURE [ccall] Ln* ["bbcp_platform_ln"];
    PROCEDURE [ccall] Exit* ["bbcp_platform_exit"] (code: INTEGER);

	PROCEDURE [ccall] LoadLibrary* ["bbcp_kernel_load_library"]
		(name: SYSTEM.ADDRESS; count: INTEGER): INTEGER;
	PROCEDURE [ccall] LibrarySymbol* ["bbcp_kernel_library_symbol"]
		(library: SYSTEM.ADDRESS; libraryCount: INTEGER; symbol: SYSTEM.ADDRESS; symbolCount: INTEGER): SYSTEM.ADDRESS;

	PROCEDURE [ccall] InitFpu* ["bbcp_kernel_fpu"] (): INTEGER;
	PROCEDURE [ccall] StackBounds* ["bbcp_kernel_stack"]
		(VAR low, high: SYSTEM.ADDRESS): INTEGER;
	PROCEDURE [ccall] NativeCall* ["bbcp_kernel_call"]
		(target: SYSTEM.ADDRESS; resultKind: INTEGER; kinds, values: SYSTEM.ADDRESS;
			count: INTEGER; VAR result: LONGINT): INTEGER;
	PROCEDURE [ccall] SignatureCall* ["bbcp_kernel_call_signature"]
		(target, signature: SYSTEM.ADDRESS; signatureBytes: INTEGER;
			values: SYSTEM.ADDRESS; count: INTEGER; VAR result: LONGINT): INTEGER;
	PROCEDURE [ccall] SignatureCallCP* ["bbcp_kernel_call_signature_cp"]
		(target, signature: SYSTEM.ADDRESS; signatureBytes: INTEGER;
			values: SYSTEM.ADDRESS; count: INTEGER; VAR result: LONGINT): INTEGER;
	PROCEDURE [ccall] ScanRootsAddress* ["bbcp_kernel_scan_roots_address"] (visit: SYSTEM.ADDRESS): INTEGER;
	PROCEDURE [ccall] ScanRoots* ["bbcp_kernel_scan_roots"] (visit: RootVisitor): INTEGER;
	PROCEDURE [ccall] Try* ["bbcp_kernel_try"]
		(body: TryHandler; a, b, c: SYSTEM.ADDRESS; handler: TrapHandler): INTEGER;
	PROCEDURE [ccall] TryAddress* ["bbcp_kernel_try_address"]
		(body, a, b, c, handler: SYSTEM.ADDRESS): INTEGER;
	PROCEDURE [ccall] TryNative* ["bbcp_kernel_try_native"]
		(body: TryHandler; a, b, c: SYSTEM.ADDRESS; handler: TrapHandler;
			low, high: SYSTEM.ADDRESS): INTEGER;
	PROCEDURE [ccall] TryNativeAddress* ["bbcp_kernel_try_native_address"]
		(body, a, b, c, handler, low, high: SYSTEM.ADDRESS): INTEGER;
	PROCEDURE [ccall] RegisterCode* ["bbcp_kernel_register_code"]
		(low, high: SYSTEM.ADDRESS): INTEGER;
	PROCEDURE [ccall] NativeContext* ["bbcp_kernel_native_context"]
		(VAR pc, sp, fp: SYSTEM.ADDRESS): INTEGER;
	PROCEDURE [ccall] TrapInfo* ["bbcp_kernel_trap_info"]
		(VAR pc, sp, fp: SYSTEM.ADDRESS; VAR error: INTEGER;
			VAR value: SYSTEM.ADDRESS; VAR recursive: INTEGER): INTEGER;
	PROCEDURE [ccall] TrapFrame* ["bbcp_kernel_trap_frame"]
		(index: INTEGER; VAR pc, fp: SYSTEM.ADDRESS): INTEGER;
	PROCEDURE [ccall] TrapValue* ["bbcp_kernel_trap_value"]
		(index, offset, width: INTEGER; VAR value: LONGINT): INTEGER;
	PROCEDURE [ccall] TrapIndirect* ["bbcp_kernel_trap_indirect"]
		(index, offset, width: INTEGER; VAR value: LONGINT): INTEGER;
	PROCEDURE [ccall] TrapIndirectAt* ["bbcp_kernel_trap_indirect_at"]
		(index, offset, displacement, width: INTEGER; VAR value: LONGINT): INTEGER;
	PROCEDURE [ccall] Raise* ["bbcp_kernel_raise"] (error: INTEGER; value: SYSTEM.ADDRESS);
END DarwinKernelLib.
