[CmdletBinding(SupportsShouldProcess)]
param(
    [Parameter(Mandatory)]
    [ValidatePattern('^[0-9a-fA-F]{40}$')]
    [string]$Thumbprint,
    [Parameter(Mandatory)]
    [ValidatePattern('^https?://\S+$')]
    [string]$TimestampUrl
)

$ErrorActionPreference = 'Stop'
$file = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\dist\bin\Kadruno.exe')).Path
$certificate = Get-ChildItem Cert:\CurrentUser\My -CodeSigningCert |
    Where-Object { $_.Thumbprint -eq $Thumbprint -and $_.HasPrivateKey }
if (!$certificate) { throw 'Code signing certificate with private key not found in CurrentUser\My.' }
if (!$certificate.Verify()) { throw 'Certificate chain validation failed.' }
$tool = (Get-Command signtool.exe -CommandType Application).Source
if ($PSCmdlet.ShouldProcess($file, "Sign as $($certificate.Subject)")) {
    & $tool sign /sha1 $Thumbprint /fd SHA256 /tr $TimestampUrl /td SHA256 $file
    if ($LASTEXITCODE -ne 0) { throw 'Signing or timestamping failed.' }
    & $tool verify /pa /tw $file
    if ($LASTEXITCODE -ne 0) { throw 'Authenticode verification failed.' }
}
