MODULE NativePaketHttpSteps;
(* Helper for NativePaketHttp, loaded after LinInit has installed the fonts
   (PaketHttp's module body needs Fonts.dir). *)
IMPORT PaketHttp;

PROCEDURE SetPort* (IN port: ARRAY OF CHAR);
BEGIN PaketHttp.testPort := port$ END SetPort;

PROCEDURE Get* (IN url, name: ARRAY OF CHAR);
BEGIN PaketHttp.Download(url, "", name, PaketHttp.silent) END Get;
END NativePaketHttpSteps.
