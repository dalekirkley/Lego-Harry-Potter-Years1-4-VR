# Developer tool: read floats from the running game's memory (read-only).
# Usage: tools\peek.ps1 -Address 0x010D46F0 [-Count 64] [-Process LEGOHarryPotter]
param([Parameter(Mandatory)][string[]]$Address, [int]$Count = 64, [string]$Process = 'LEGOHarryPotter')
$ErrorActionPreference = 'Stop'
if (-not ('Peek.Native' -as [type])) {
Add-Type -Namespace Peek -Name Native -MemberDefinition @'
[DllImport("kernel32.dll", SetLastError=true)] public static extern IntPtr OpenProcess(uint access, bool inherit, int pid);
[DllImport("kernel32.dll", SetLastError=true)] public static extern bool ReadProcessMemory(IntPtr h, IntPtr addr, byte[] buf, int size, out int read);
[DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
'@
}
$p = Get-Process $Process | Select-Object -First 1
$h = [Peek.Native]::OpenProcess(0x0410, $false, $p.Id)  # PROCESS_QUERY_INFORMATION | PROCESS_VM_READ
if ($h -eq [IntPtr]::Zero) { throw 'OpenProcess failed' }
try {
    foreach ($a in ($Address -split '[,\s]+' | Where-Object { $_ })) {
        $addr = [Convert]::ToInt64(($a -replace '^0x', ''), 16)
        $buf = New-Object byte[] ($Count * 4); $read = 0
        if (-not [Peek.Native]::ReadProcessMemory($h, [IntPtr]$addr, $buf, $buf.Length, [ref]$read)) { "0x{0:X8}: unreadable" -f $addr; continue }
        "== 0x{0:X8} ==" -f $addr
        for ($i = 0; $i -lt $Count; $i += 4) {
            $v = 0..3 | ForEach-Object { [BitConverter]::ToSingle($buf, ($i + $_) * 4) }
            "  +{0:X3} [{1,10:F5} {2,10:F5} {3,10:F5} {4,10:F5}]" -f ($i * 4), $v[0], $v[1], $v[2], $v[3]
        }
    }
} finally { [void][Peek.Native]::CloseHandle($h) }
