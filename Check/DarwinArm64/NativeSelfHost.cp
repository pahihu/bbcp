MODULE NativeSelfHost;
IMPORT V:=DevCPVarm64;
BEGIN
 V.CompileOCF("CPM.cp");
 V.CompileOCF("CPT.cp");
 V.CompileOCF("CPS.cp");
 V.CompileOCF("CPB.cp");
 V.CompileOCF("CPP.cp");
 V.CompileOCF("CPLP64.cp");
 V.CompileOCF("CPEarm64.cp");
 V.CompileOCF("CPLarm64.cp");
 V.CompileOCF("CPCarm64.cp");
 V.CompileOCF("CPVarm64.cp")
END NativeSelfHost.
