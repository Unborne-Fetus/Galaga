$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$target = $env:GALAGA_UPDATE_TARGET
$staged = $env:GALAGA_UPDATE_STAGED
$backup = $staged + '.bak'
if ($env:GALAGA_UPDATE_MODE -eq 'apply') {
    $replaced = $false
    try {
        $parent = Get-Process -Id ([int]$env:GALAGA_UPDATE_PID) -ErrorAction SilentlyContinue
        if ($parent -and -not $parent.WaitForExit(30000)) {
            throw 'Galaga did not exit. Close other copies of Galaga and try again.'
        }
        [IO.File]::Replace($staged, $target, $backup)
        $replaced = $true
        Start-Process -FilePath $target -WorkingDirectory ([IO.Path]::GetDirectoryName($target))
    } catch {
        $errorText = $_.Exception.Message
        [Console]::Error.WriteLine($errorText)
        if ($replaced -and [IO.File]::Exists($backup)) {
            try { [IO.File]::Replace($backup, $target, $null) } catch {
                $errorText += (' Backup retained at ' + $backup)
            }
        }
        try {
            Add-Type -AssemblyName System.Windows.Forms
            [void][Windows.Forms.MessageBox]::Show($errorText, 'Galaga update was not installed')
        } catch {}
        exit 1
    } finally {
        if ([IO.File]::Exists($staged)) { Remove-Item -LiteralPath $staged -ErrorAction SilentlyContinue }
    }
    Remove-Item -LiteralPath $backup -ErrorAction SilentlyContinue
    exit 0
}
$tag = $env:GALAGA_UPDATE_TAG
if ($tag -cnotmatch '^native-v[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)*)?$') { exit 1 }
$root = 'https://github.com/Unborne-Fetus/Galaga/releases/download/' + $tag + '/'
$zipName = 'Galaga-Native-Windows.zip'
$zip = $staged + '.zip'
$sumPath = $staged + '.sha256'
try {
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    Invoke-WebRequest -UseBasicParsing -Uri ($root + 'SHA256SUMS.txt') -OutFile $sumPath -TimeoutSec 15
    if ((Get-Item -LiteralPath $sumPath).Length -gt 32768) { throw 'Invalid checksum file.' }
    $checksum = [IO.File]::ReadAllText($sumPath)
    $line = @($checksum -split '\r?\n' | Where-Object { $_ -cmatch '^[a-f0-9]{64}  Galaga-Native-Windows\.zip$' })
    if ($line.Count -ne 1) { throw 'Missing package checksum.' }
    Invoke-WebRequest -UseBasicParsing -Uri ($root + $zipName) -OutFile $zip -TimeoutSec 45
    $stream = [IO.File]::OpenRead($zip)
    try {
        $sha = [Security.Cryptography.SHA256]::Create()
        try { $digest = [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-', '').ToLowerInvariant() }
        finally { $sha.Dispose() }
    } finally { $stream.Dispose() }
    if ($digest -cne $line[0].Substring(0,64)) {
        throw 'Package checksum mismatch.'
    }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive = [IO.Compression.ZipFile]::OpenRead($zip)
    try {
        $entries = @($archive.Entries | Where-Object { $_.FullName -ceq 'galaga.exe' })
        if ($entries.Count -ne 1 -or $entries[0].Length -lt 4096 -or $entries[0].Length -gt 32000000) {
            throw 'Invalid Galaga executable in download.'
        }
        $inputStream = $entries[0].Open()
        try {
            $outputStream = [IO.File]::Open($staged, [IO.FileMode]::Truncate, [IO.FileAccess]::Write, [IO.FileShare]::None)
            try { $inputStream.CopyTo($outputStream) } finally { $outputStream.Dispose() }
        } finally { $inputStream.Dispose() }
    } finally { $archive.Dispose() }
    if (-not (Get-Process -Id ([int]$env:GALAGA_UPDATE_PID) -ErrorAction SilentlyContinue)) {
        throw 'Galaga closed before the update was ready.'
    }
    exit 0
} catch {
    [Console]::Error.WriteLine($_.Exception.Message)
    Remove-Item -LiteralPath $staged -ErrorAction SilentlyContinue
    exit 1
} finally {
    Remove-Item -LiteralPath $zip,$sumPath -ErrorAction SilentlyContinue
}
