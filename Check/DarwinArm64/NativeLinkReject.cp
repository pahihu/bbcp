MODULE NativeLinkReject;
IMPORT L:=DevCPLinkArm64;
VAR im: L.Image;
BEGIN
 im:=L.New(); L.Add(im,"System/Code/Kernel.ocf"); L.Add(im,"Reject.ocf");
 ASSERT(L.WriteHeader(im,"rejected-image.h"))
END NativeLinkReject.
