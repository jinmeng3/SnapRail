param([Parameter(Mandatory = $true)][string]$OutputHeader)

$ErrorActionPreference = 'Stop'
$files = [ordered]@{
    QR_HELPER = 'build\SnapRail_qr.exe'
    QR_LICENSE = 'build\LICENSE-ZXing.txt'
}
$sha256 = [System.Security.Cryptography.SHA256]::Create()
try {
    $lines = foreach ($name in $files.Keys) {
        $file = Get-Item -LiteralPath $files[$name]
        $stream = $file.OpenRead()
        try {
            $hash = [BitConverter]::ToString($sha256.ComputeHash($stream))
            '#define {0}_SIZE {1}u' -f $name, $stream.Length
            '#define {0}_SHA {{ {1} }}' -f $name, ($hash -replace '([0-9A-F]{2})-?', '0x$1,')
        } finally {
            $stream.Dispose()
        }
    }
    Set-Content -LiteralPath $OutputHeader -Encoding Ascii -Value $lines
} finally {
    $sha256.Dispose()
}
