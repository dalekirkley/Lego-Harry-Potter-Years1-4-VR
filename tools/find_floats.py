# Developer tool (read-only): search the running game's writable data memory
# for a run of float values (e.g. a matrix row seen in a frame dump) and print
# where each hit lives. Never reads code/image pages and never writes anything
# out but the hit addresses (D-005).
#   python tools/find_floats.py 12.9108 1.8991 -29.3993 [--tol 0.001]
import ctypes, ctypes.wintypes as w, struct, sys, subprocess

vals = [float(v) for v in sys.argv[1:] if not v.startswith('--')]
tol = float(sys.argv[sys.argv.index('--tol') + 1]) if '--tol' in sys.argv else 1e-3
vals = [v for v in vals if not (v == tol and '--tol' in sys.argv)]

pid = int(subprocess.check_output(['powershell', '-NoProfile', '-Command',
                                   '(Get-Process LEGOHarryPotter).Id']).strip())
k = ctypes.WinDLL('kernel32', use_last_error=True)


class MBI(ctypes.Structure):
    _fields_ = [('BaseAddress', ctypes.c_void_p), ('AllocationBase', ctypes.c_void_p),
                ('AllocationProtect', w.DWORD), ('PartitionId', w.WORD), ('RegionSize', ctypes.c_size_t),
                ('State', w.DWORD), ('Protect', w.DWORD), ('Type', w.DWORD)]


k.OpenProcess.restype = w.HANDLE
k.VirtualQueryEx.argtypes = [w.HANDLE, ctypes.c_void_p, ctypes.POINTER(MBI), ctypes.c_size_t]
k.ReadProcessMemory.argtypes = [w.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t,
                                ctypes.POINTER(ctypes.c_size_t)]
h = k.OpenProcess(0x0400 | 0x0010, False, pid)
first = struct.pack('<f', vals[0])
addr, hits = 0x10000, 0
m = MBI()
while addr < 0x7FFF0000 and k.VirtualQueryEx(h, addr, ctypes.byref(m), ctypes.sizeof(m)):
    base, size = m.BaseAddress or 0, m.RegionSize
    if m.State == 0x1000 and m.Type != 0x1000000 and (m.Protect & 0xFF) in (0x04, 0x08, 0x40) and not m.Protect & 0x100:
        buf = ctypes.create_string_buffer(size)
        got = ctypes.c_size_t()
        if k.ReadProcessMemory(h, base, buf, size, ctypes.byref(got)):
            data = buf.raw[:got.value]
            n = len(data) // 4
            fl = struct.unpack('<%df' % n, data[:n * 4])
            for i in range(n - len(vals)):
                if abs(fl[i] - vals[0]) <= tol and all(abs(fl[i + j] - vals[j]) <= tol for j in range(1, len(vals))):
                    hits += 1
                    print('hit 0x%08X (region 0x%08X type %s)' % (base + i * 4, base, hex(m.Type)))
                    if hits >= 40:
                        sys.exit(0)
    addr = base + size
print(hits, 'hit(s)')
