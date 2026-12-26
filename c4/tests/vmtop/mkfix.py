#!/usr/bin/env python3
# mkfix.py OUT -- vmtop's fixture (VMTOP_FIXTURE, btop_collect_hv.c): the
# hypervisor's answers for updates 0..7 of a made-up c4pc with four
# processors and five machines, as hv.c writes them (docs/c4pc-vmtop.md in
# c4 for the task records):
#   0 control  VM 0, 2 CPUs
#   1 build2   running, 64-bit, 2 CPUs; reports its tasks: init, sh, sshd
#              and its thread, a spin taking a CPU, and a task whose name
#              and command line hold terminal escapes (shown as ?)
#   2 web      paused; its last record 40 s old
#   3 linux    Linux on OpenRISC: no word line, no record ever
#   4 old      stopped
import os, struct, sys

out = sys.argv[1]
CPMS, STEP = 200000, 2000

def le32(v): return struct.pack('<I', v & 0xffffffff)
def le64(v): return struct.pack('<Q', v & 0xffffffffffffffff)

def tasks_record(state, bits, put, now, gms, tasks, ncpu=2, total=None):
    head = b'TSK1' + struct.pack('<HH', 64, 128) + le32(len(tasks)) + le32(total or len(tasks))
    head += le32(gms) + le32(gms // 2) + le32(ncpu) + le32(CPMS) + le32(262144) + le32(90000)
    head += le64(5000) + le64(7000) + le32(1) + le32(0)
    assert len(head) == 64
    body = b''
    for (tid, parent, tgid, st, uid, nice, cpu, memk, start, user, kern, name, cmd) in tasks:
        e = le32(tid) + le32(parent) + le32(tgid) + st.encode() + b'\0\0\0' + le32(uid) + le32(nice) + le32(cpu)
        e += le32(memk) + le32(start) + le32(1234) + le64(user) + le64(kern)
        e += name.ljust(16, b'\0')[:16] + cmd.ljust(56, b'\0')[:56]
        assert len(e) == 128
        body += e
    hdr = b'HVT1' + le32(32) + le32(state) + le32(bits) + le64(put) + le64(now)
    return hdr + head + body

def write(u, name, data):
    d = os.path.join(out, str(u))
    os.makedirs(d, exist_ok=True)
    with open(os.path.join(d, name), 'wb') as f:
        f.write(data if isinstance(data, bytes) else data.encode())

for u in range(8):
    up = 600000 + u * STEP
    # c4pc's four processors: 0 and 1 half busy, 2 a quarter, 3 idle
    pid = [u * STEP // 2, u * STEP // 2, u * STEP * 3 // 4, u * STEP]
    host = ('processor Intel(R) Core(TM) i7-8700 CPU @ 3.20GHz\nprocessors 6 (the CPU says), c4pc on 4\n'
            'clock 3192 MHz\nmemory 8192 MB\ndisk 30720 MB, ahci0\nnic e1000\nuptime %d\nidle %d\nio %d %d\ndiskio0 %d %d\n'
            % (up, sum(pid), u * 4096, u * 8192, u * 4096, u * 8192))
    host += ''.join('pidle%d %d\n' % (k, 100000 + v) for k, v in enumerate(pid))
    host += 'or1k cd\nwords 32 64\n'
    write(u, 'host', host)
    write(u, 'count', '8\n')
    write(u, 'netinfo', 'network 0 nat nat 10.4.0.0/24 gw 10.4.0.1 outside frames %d bytes %d\n' % (u * 50, u * 60000))
    for i, st in enumerate([2, 2, 4, 2, 3, 0, 0, 0]):
        write(u, 'state.%d' % i, '%d\n' % st)
    write(u, 'info.0', 'id 0\nname control\nstate running\nmb 512\ncpu0 %d\ncpu1 %d\ncpus 2\nplacement auto\n'
          'net %d %d %d %d 0\nnetip 10.4.0.1\nheap 524288\nheapused 210000\nswapslots 0\nswapused 0\n'
          'idle0 %d\nidle1 %d\nattached no\nbits 32\nnic 192.168.1.50/24 gw 192.168.1.1 dns 192.168.1.1 mtu 1500\n'
          'nat flows 3 out 10 in 12 drops lease 0 frag 0 ttl 0 noflow 0 proto 0 arp 0 icmperr 0 evicted 0\n'
          % (u * 10**8, u * 10**8, u * 30, u * 40, u * 30000, u * 4000, 10000 + u * STEP * 9 // 10, 10000 + u * STEP))
    write(u, 'info.1', 'id 1\nname build2\nstate running\nmb 256\ncycles %d\nprocessor 1\ncpuproc0 1\ncpuproc1 2\n'
          'cpu0 %d\ncpu1 %d\nmmu yes\ncpus 2\nbits 64\nscreen text\nnet %d %d %d %d 0\nnetip 10.4.0.2\n'
          'heap 262144\nheapused 90000\nswapslots 1024\nswapused 100\nblk0 %d %d 536870912 hd0\nidle0 %d\nidle1 %d\n'
          'netmode nat 10.4.0.2\nattached no\n'
          % (u * 4 * 10**8, u * 2 * 10**8, u * 2 * 10**8, u * 80, u * 90, u * 120000, u * 6000, u * 10, u * 20,
             5000 + u * STEP // 10, 5000 + u * STEP))
    write(u, 'info.2', 'id 2\nname web\nstate paused\nmb 128\ncycles 999\nprocessor 2\ncpuproc0 2\ncpu0 999\nmmu yes\n'
          'cpus 1\nbits 32\nnet 5 5 500 500 0\nnetip 10.4.0.3\nheap 131072\nheapused 40000\nswapslots 0\nswapused 0\n'
          'idle0 7000\nnetmode nat 10.4.0.3\nattached no\n')
    write(u, 'info.3', 'id 3\nname linux\nstate running\nmb 64\nsystem linux-openrisc1000\nnet %d %d %d %d 0\n'
          'netip 10.4.0.4\ncycles %d\ncpu0 %d\nidle0 %d\nprocessor 3\ncpuproc0 3\nmmu yes\ncpus 1\nattached no\n'
          % (u * 3, u * 3, u * 900, u * 900, u * 10**7, u * 10**7, 3000 + u * STEP * 3 // 4))
    write(u, 'info.4', 'id 4\nname old\nstate halted\nmb 64\nstatus 0\nmmu yes\ncpus 1\nbits 32\nattached no\n')
    gms = 400000 + u * STEP
    spin = u * STEP * CPMS * 95 // 100          # 95% of one of its two CPUs
    t = [(1, 0, 1, 'R', 0, 0, 0, 0, 0, gms * CPMS, 0, b'idle', b''),
         (2, 0, 2, 'S', 0, 0, -1, 120, 10, 400000, 90000, b'init', b'/bin/init'),
         (5, 2, 5, 'S', 1000, 0, -1, 300, 5000, 2000000, 800000, b'sh', b'-sh'),
         (7, 2, 7, 'S', 0, 0, -1, 900, 2000, 3000000, 1000000, b'sshd', b'/bin/sshd -F'),
         (8, 7, 7, 'S', 0, 0, -1, 0, 2100, 500000 + u * 1000000, 0, b'sshd', b''),
         (9, 5, 9, 'R', 1000, 5, 1, 64, 300000, 10**9 + spin, 4000 + u, b'spin', b'spin 100000'),
         (11, 5, 11, 'S', 1000, 0, -1, 32, 350000, 1000, 1000, b'\x1b]0;pwn\x07', b'evil \x1b[2J\x1b]0;pwn\x07 x')]
    write(u, 'tasks.1', tasks_record(2, 64, up - 500, up, gms, t))
    write(u, 'tasks.2', tasks_record(4, 32, 560000, up, 380000, t[:4], ncpu=1))
    write(u, 'tasks.3', b'HVT1' + le32(32) + le32(2) + le32(32) + le64(0) + le64(up))
