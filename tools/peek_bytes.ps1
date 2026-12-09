# Developer tool: copy a small range of the running game's memory to a file
# (read-only; used to disassemble a few hundred bytes around a hook point).
# Refuses ranges over 64 KB: we never write out a whole decrypted image (D-005).
param([Parameter(Mandatory)][string]$Address, [Parameter(Mandatory)][int]$Length,
      [Parameter(Mandatory)][string]$OutFile, [string]$Process = 'LEGOHarryPotter')
$ErrorActionPreference = 'Stop'
if ($Length -gt 65536) { throw 'Refusing ranges over 64 KB (see DECISIONS D-005).' }
if (-not ('Peek.Native' -as [type])) {
Add-Type -Namespace Peek -Name Native -MemberDefinition @'
[DllImport("kernel32.dll", SetLastError=true)] public static extern IntPtr OpenProcess(uint access, bool inherit, int pid);
[DllImport("kernel32.dll", SetLastError=true)] public static extern bool ReadProcessMemory(IntPtr h, IntPtr addr, byte[] buf, int size, out int read);
[DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
'@
}
$p = Get-Process $Process | Select-Object -First 1
$h = [Peek.Native]::OpenProcess(0x0410, $false, $p.Id)
try {
    $addr = [Convert]::ToInt64(($Address -replace '^0x', ''), 16)
    $buf = New-Object byte[] $Length; $read = 0
    if (-not [Peek.Native]::ReadProcessMemory($h, [IntPtr]$addr, $buf, $Length, [ref]$read)) { throw 'read failed' }
    [IO.File]::WriteAllBytes($OutFile, $buf)
    "wrote $read bytes from 0x{0:X8} to $OutFile" -f $addr
} finally { [void][Peek.Native]::CloseHandle($h) }
