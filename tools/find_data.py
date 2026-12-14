# Developer tool (read-only, D-005): search the running game's data memory
# (heap, not the exe's code) for text or bytes; prints addresses and a little
# context only.   python tools/find_data.py --text "Extras..."  [--utf16]
#                 python tools/find_data.py --hex "78 56 34 12"
import ctypes, ctypes.wintypes as w, sys, subprocess, re, argparse
ap = argparse.ArgumentParser(); ap.add_argument('--text'); ap.add_argument('--hex'); ap.add_argument('--utf16', action='store_true')
ap.add_argument('--max', type=int, default=40); a = ap.parse_args()
if a.text: pat = a.text.encode('utf-16-le' if a.utf16 else 'latin-1')
else: pat = bytes(int(x, 16) for x in a.hex.split())
pid = int(subprocess.check_output(['powershell', '-NoProfile', '-Command', '(Get-Process LEGOHarryPotter).Id']).strip())
k = ctypes.WinDLL('kernel32', use_last_error=True)
k.OpenProcess.restype = w.HANDLE
h = k.OpenProcess(0x0410, False, pid)
class MBI(ctypes.Structure):
    _fields_ = [('BaseAddress', ctypes.c_void_p), ('AllocationBase', ctypes.c_void_p), ('AllocationProtect', w.DWORD),
                ('RegionSize', ctypes.c_size_t), ('State', w.DWORD), ('Protect', w.DWORD), ('Type', w.DWORD)]
addr, hits = 0x10000, []
mbi = MBI()
while addr < 0x7FFF0000 and k.VirtualQueryEx(h, ctypes.c_void_p(addr), ctypes.byref(mbi), ctypes.sizeof(mbi)):
    size = mbi.RegionSize
    if mbi.State == 0x1000 and (mbi.Protect & 0xEE) and not (mbi.Protect & 0x100) and not (mbi.Protect & 0xF0 and mbi.Type == 0x1000000 and mbi.Protect & 0x10):
        buf = ctypes.create_string_buffer(size); got = ctypes.c_size_t()
        if k.ReadProcessMemory(h, ctypes.c_void_p(addr), buf, size, ctypes.byref(got)) or got.value:
            d = buf.raw[:got.value]
            for m in re.finditer(re.escape(pat), d):
                s = max(0, m.start() - 16)
                hits.append((addr + m.start(), d[s:m.end() + 24]))
    addr += size
print(len(hits), 'hit(s)')
for x, ctx in hits[:a.max]: print('%08X' % x, ctx)
