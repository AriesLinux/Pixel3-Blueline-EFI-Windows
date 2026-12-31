$ErrorActionPreference = "Stop"

# 1. Prepare clean stage directory
$stage = "$PSScriptRoot\touch_signed"
New-Item -ItemType Directory -Force -Path $stage | Out-Null

# Copy patched stfts521.sys from WSL stage
# Place your patched stfts521.sys inside $stage before running, or pass via $env:PATCHED_STFTS_SYS
if ($env:PATCHED_STFTS_SYS -and (Test-Path $env:PATCHED_STFTS_SYS)) { Copy-Item $env:PATCHED_STFTS_SYS "$stage\stfts521.sys" -Force }

# Write standard HIDClass stfts521.inf WITH CatalogFile=stfts521.cat and newer DriverVer
$inf = @"
[Version]
Signature="`$WINDOWS NT`$"
Class=HIDClass
ClassGuid={745a17a0-74d3-11d0-b6fe-00a0c90f57da}
Provider=%ProviderString%
DriverVer = 02/08/2022,13.31.58.739
CatalogFile=stfts521.cat

[Manufacturer]
%ManufacturerString%=Microsoft,NTARM64.6.1

[Microsoft.NTARM64.6.1]
%DeviceDesc%=stfts521, ACPI\STFT0521

[stfts521.NT]
CopyFiles=KMDriverCopy

[stfts521.NT.hw]
AddReg=stfts521_AddReg

[stfts521.NT.Services]
AddService=stfts521,0,stfts521_Service_Inst,
AddService=mshidkmdf,0x00000002,mshidkmdf_Service_Inst

[stfts521_AddReg]
HKR,,"LowerFilters",0x00010008,"stfts521"
HKR,,"XRevert",0x00010001,0
HKR,,"YRevert",0x00010001,0
HKR,,"XYExchange",0x00010001,0
HKR,,"XMin",0x00010001,0
HKR,,"XMax",0x00010001,1079
HKR,,"YMin",0x00010001,0
HKR,,"YMax",0x00010001,2159

[mshidkmdf_Service_Inst]
ServiceType    = 1
StartType      = 3
ErrorControl   = 1
ServiceBinary  = %12%\mshidkmdf.sys

[stfts521_Service_Inst]
DisplayName    = %ServiceDesc%
ServiceType    = 1
StartType      = 3
ErrorControl   = 1
ServiceBinary  = %12%\stfts521.sys

[stfts521.NT.Wdf]
KmdfService=stfts521, stfts521_wdfsect

[stfts521_wdfsect]
KmdfLibraryVersion=1.15

[KMDriverCopy]
stfts521.sys

[SourceDisksNames]
1=%DiskDesc%,,,

[SourceDisksFiles]
stfts521.sys=1

[DestinationDirs]
KMDriverCopy=12

[Strings]
ProviderString     = "Pixel3 WOA Test"
ManufacturerString = "Pixel3 WOA Test"
DeviceDesc         = "ST FingerTipS Touchscreen Controller (Pixel 3)"
ServiceDesc        = "ST FingerTipS Touchscreen Controller Service"
DiskDesc           = "ST FingerTipS Touchscreen Controller Installation Disk"
"@ -replace "`r?`n", "`r`n"
[System.IO.File]::WriteAllText("$stage\stfts521.inf", $inf, [System.Text.Encoding]::Unicode)

# 2. Recreate CodeSigning self-signed cert valid from 2010 to 2099 (immune to UEFI RTC clock skew!)
Get-ChildItem Cert:\CurrentUser\My | Where-Object { $_.Subject -eq "CN=Pixel3 WOA Touch Test CA" } | Remove-Item -Force -ErrorAction SilentlyContinue
$cert = New-SelfSignedCertificate `
    -Type CodeSigningCert `
    -Subject "CN=Pixel3 WOA Touch Test CA" `
    -CertStoreLocation "Cert:\CurrentUser\My" `
    -KeyAlgorithm RSA `
    -KeyLength 2048 `
    -HashAlgorithm SHA256 `
    -NotBefore (Get-Date "2010-01-01") `
    -NotAfter (Get-Date "2099-12-31")
Write-Host "Using Test Cert Thumbprint:" $cert.Thumbprint "NotBefore:" $cert.NotBefore "NotAfter:" $cert.NotAfter

# 3. Sign stfts521.sys first (so PE Authenticode signature + checksum are valid before hashing into .cat)
$sigSys = Set-AuthenticodeSignature -FilePath "$stage\stfts521.sys" -Certificate $cert -HashAlgorithm SHA256
Write-Host "stfts521.sys signature status:" $sigSys.Status $sigSys.StatusMessage

# 4. Build standard Windows driver catalog (.cat) using native wintrust.dll CryptCATCDF* APIs
$cdfPath = "$stage\stfts521.cdf"
$catPath = "$stage\stfts521.cat"
if (Test-Path $catPath) { Remove-Item $catPath -Force }

$cdf = @"
[CatalogHeader]
Name=$catPath
PublicVersion=0x0000001
EncodingType=0x00010001
CATATTR1=0x10010001:OS:_v100_ARM64
CATATTR2=0x10010001:HWID1:acpi\stft0521
CatalogVersion=2
HashAlgorithms=SHA256

[CatalogFiles]
<hash>stfts521.sys=$stage\stfts521.sys
<hash>stfts521.sysATTR1=0x10010001:OSAttr:2:10.0
<hash>stfts521.sysATTR2=0x10010001:File:stfts521.sys
<hash>stfts521.inf=$stage\stfts521.inf
<hash>stfts521.infATTR1=0x10010001:OSAttr:2:10.0
<hash>stfts521.infATTR2=0x10010001:File:stfts521.inf
"@ -replace "`r?`n", "`r`n"
[System.IO.File]::WriteAllText($cdfPath, $cdf, [System.Text.Encoding]::ASCII)

Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;

[StructLayout(LayoutKind.Sequential)]
public struct CRYPTCATCDF {
    public uint cbStruct;
    public IntPtr hFile;
    public uint dwCurFilePos;
    public uint dwLastMemberOffset;
    public int fEOF;
    public IntPtr pwszResultDir;
    public IntPtr hCATStore;
}

public static class CatMaker {
    public delegate void PFN_CDF_PARSE_ERROR_CALLBACK(uint dwErrorArea, uint dwLocalError, [MarshalAs(UnmanagedType.LPWStr)] string pwszLine);

    [DllImport("wintrust.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern IntPtr CryptCATCDFOpen(string pwszFilePath, PFN_CDF_PARSE_ERROR_CALLBACK pfnParseError);

    [DllImport("wintrust.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern IntPtr CryptCATCDFEnumCatAttributes(
        IntPtr pCDF,
        IntPtr pPrevAttr,
        PFN_CDF_PARSE_ERROR_CALLBACK pfnParseError);

    [DllImport("wintrust.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern IntPtr CryptCATCDFEnumMembersByCDFTagEx(
        IntPtr pCDF,
        IntPtr pwszPrevCDFTag,
        PFN_CDF_PARSE_ERROR_CALLBACK pfnParseError,
        ref IntPtr ppMember,
        bool fContinueOnError,
        IntPtr pvReserved);

    [DllImport("wintrust.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern IntPtr CryptCATCDFEnumAttributesWithCDFTag(
        IntPtr pCDF,
        IntPtr pwszMemberTag,
        IntPtr pMember,
        IntPtr pPrevAttr,
        PFN_CDF_PARSE_ERROR_CALLBACK pfnParseError);

    [DllImport("wintrust.dll", SetLastError = true)]
    public static extern bool CryptCATPersistStore(IntPtr hCatalog);

    [DllImport("wintrust.dll", SetLastError = true)]
    public static extern bool CryptCATCDFClose(IntPtr pCDF);

    [DllImport("crypt32.dll", SetLastError = true)]
    public static extern bool CertSerializeCertificateStoreElement(
        IntPtr pCertContext,
        uint dwFlags,
        byte[] pbElement,
        ref uint pcbElement);

    public static void BuildCat(string cdfPath) {
        PFN_CDF_PARSE_ERROR_CALLBACK cb = (area, err, line) => {
            Console.WriteLine("CDF Error area=" + area + " err=0x" + err.ToString("X") + " line=" + line);
        };
        IntPtr pCdf = CryptCATCDFOpen(cdfPath, cb);
        if (pCdf == IntPtr.Zero) {
            throw new Exception("CryptCATCDFOpen failed: 0x" + Marshal.GetLastWin32Error().ToString("X"));
        }
        try {
            IntPtr catAttr = IntPtr.Zero;
            while ((catAttr = CryptCATCDFEnumCatAttributes(pCdf, catAttr, cb)) != IntPtr.Zero) {
                Console.WriteLine("Added catalog attr");
            }
            IntPtr tag = IntPtr.Zero;
            IntPtr member = IntPtr.Zero;
            while (true) {
                tag = CryptCATCDFEnumMembersByCDFTagEx(pCdf, tag, cb, ref member, false, IntPtr.Zero);
                if (tag == IntPtr.Zero) break;
                Console.WriteLine("Added catalog member: " + Marshal.PtrToStringUni(tag));
                IntPtr mAttr = IntPtr.Zero;
                while ((mAttr = CryptCATCDFEnumAttributesWithCDFTag(pCdf, tag, member, mAttr, cb)) != IntPtr.Zero) {
                    Console.WriteLine("  Added member attr");
                }
            }
            CRYPTCATCDF cdfStruct = (CRYPTCATCDF)Marshal.PtrToStructure(pCdf, typeof(CRYPTCATCDF));
            if (!CryptCATPersistStore(cdfStruct.hCATStore)) {
                throw new Exception("CryptCATPersistStore failed: 0x" + Marshal.GetLastWin32Error().ToString("X"));
            }
        } finally {
            CryptCATCDFClose(pCdf);
        }
    }

    public static byte[] SerializeCert(IntPtr certHandle) {
        uint cb = 0;
        CertSerializeCertificateStoreElement(certHandle, 0, null, ref cb);
        byte[] buf = new byte[cb];
        if (!CertSerializeCertificateStoreElement(certHandle, 0, buf, ref cb)) {
            throw new Exception("CertSerializeCertificateStoreElement failed: 0x" + Marshal.GetLastWin32Error().ToString("X"));
        }
        return buf;
    }
}
"@

Push-Location $stage
try {
    [CatMaker]::BuildCat($cdfPath)
} finally {
    Pop-Location
}

if (-not (Test-Path $catPath)) { throw "stfts521.cat was not created!" }

# 5. Sign stfts521.cat
$sigCat = Set-AuthenticodeSignature -FilePath $catPath -Certificate $cert -HashAlgorithm SHA256
Write-Host "stfts521.cat signature status:" $sigCat.Status $sigCat.StatusMessage

# 6. Export Windows-native serialized certificate registry Blob for WinPE ROOT + TrustedPublisher
$blob = [CatMaker]::SerializeCert($cert.Handle)
$hex = ($blob | ForEach-Object { "{0:x2}" -f $_ }) -join ","
$tp = $cert.Thumbprint.ToUpper()
$reg = @"
Windows Registry Editor Version 5.00

[HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\SystemCertificates\ROOT\Certificates\$tp]
"Blob"=hex:$hex

[HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\SystemCertificates\TrustedPublisher\Certificates\$tp]
"Blob"=hex:$hex
"@ -replace "`r?`n", "`r`n"
[System.IO.File]::WriteAllText("$stage\pixel3_testcert.reg", $reg, [System.Text.Encoding]::Unicode)

Remove-Item $cdfPath -Force
Get-ChildItem $stage | Format-Table Name, Length -AutoSize
Write-Host "SIGN_SUCCESS"
