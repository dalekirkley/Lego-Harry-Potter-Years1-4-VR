# Developer tool (read-only, D-005): search the running game's code for a byte
# pattern (hex, ?? = any byte) and print only the addresses of hits. Nothing
# from the image is written anywhere.
#   python tools/find_code.py "D9 1D C4 94 E3 00"
import ctypes, ctypes.wintypes as w, sys, subprocess, re

pat = sys.argv[1].split()
rx = re.compile(b''.join(b'.' if p == '??' else re.escape(bytes([int(p, 16)])) for p in pat), re.S)
pid = int(subprocess.check_output(['powershell', '-NoProfile', '-Command', '(Get-Process LEGOHarryPotter).Id']).strip())
k = ctypes.WinDLL('kernel32', use_last_error=True)
k.OpenProcess.restype = w.HANDLE
h = k.OpenProcess(0x0410, False, pid)
start, end, chunk = 0x401000, 0xC40000, 0x10000
buf = ctypes.create_string_buffer(chunk + 64)
got = ctypes.c_size_t()
hits = []
for a in range(start, end, chunk):
    if k.ReadProcessMemory(h, ctypes.c_void_p(a), buf, chunk + 64, ctypes.byref(got)) or got.value:
        data = buf.raw[:got.value]
        for m in rx.finditer(data):
            if m.start() < chunk: hits.append(a + m.start())
print(len(hits), 'hit(s)')
for x in hits[:60]: print('%08X' % x)
