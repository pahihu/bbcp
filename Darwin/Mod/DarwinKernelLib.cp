MODULE DarwinKernelLib ["bbcp-kernel"];
	IMPORT SYSTEM;

	PROCEDURE [ccall] InitFpu* ["bbcp_kernel_fpu"] (): INTEGER;
	PROCEDURE [ccall] StackBounds* ["bbcp_kernel_stack"]
		(VAR low, high: SYSTEM.ADDRESS): INTEGER;
	PROCEDURE [ccall] NativeCall* ["bbcp_kernel_call"]
		(target: SYSTEM.ADDRESS; resultKind: INTEGER; kinds, values: SYSTEM.ADDRESS;
			count: INTEGER; VAR result: LONGINT): INTEGER;
END DarwinKernelLib.
