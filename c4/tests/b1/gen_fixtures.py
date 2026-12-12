#!/usr/bin/env python3
# gen_fixtures.py OUTDIR -- B1's fixtures: a made-up machine (cores, memory,
# disks, a network card, processes in a tree) and a run of frames for each
# set of options, so b1_c and b1_cxx draw the same things. Seeded: the same
# files every time.
import os, random, sys

OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)

NAMES = ['init', 'kthreadd', 'sshd', 'bash', 'btop', 'vi', 'top', 'cron', 'syslogd', 'httpd',
         'worker', 'python3', 'node', 'gcc', 'make', 'cc1', 'ld', 'dbus-daemon', 'agetty', 'login',
         '日本語-app', 'with space', 'very-long-process-name-here', 'x']
USERS = ['root', 'daedalus', 'code', 'www-data', 'a-very-long-user', 'nobody']


def machine(r, cores, nprocs):
    procs = []
    for pid in range(1, nprocs + 1):
        ppid = 0 if pid == 1 else r.choice([1, 1, 2] + list(range(1, pid)))
        name = r.choice(NAMES)
        args = ' '.join(r.choice(['-v', '--flag=1', '/usr/bin/x', 'file.txt', 'über', '--a-long-option-to-fill-space'])
                        for _ in range(r.randint(0, 6)))
        cmd = '/usr/bin/' + name.replace(' ', '_') + (' ' + args if args else '')
        procs.append([pid, ppid, r.choice('RSSSSDZT'), r.randint(1, 40), r.randint(10, 900) * 4096 * 16,
                      0.0, 0.0, r.randint(-5, 19), r.randint(0, 50000), r.choice(USERS), name, cmd])
    return procs


def frame_lines(r, cores, procs, t, opts):
    L = []
    tot = r.randint(0, 100)
    L.append('cpu ' + ' '.join(str(r.randint(0, 100)) for _ in range(11)).replace(str(0), str(tot), 0))
    L[-1] = 'cpu %d ' % tot + ' '.join(str(r.randint(0, 100)) for _ in range(10))
    L.append('core ' + ' '.join(str(r.randint(0, 100)) for _ in range(cores)))
    L.append('load %.2f %.2f %.2f' % (r.random() * 8, r.random() * 4, r.random() * 2))
    L.append('uptime %.2f' % (123456.0 + t * 2))
    total = 16 * 1024 ** 3
    used = r.randint(1, 15) * 1024 ** 3 + r.randint(0, 1024 ** 3)
    cached = r.randint(0, total - used)
    free = total - used - cached
    avail = free + cached
    st, sused = 4 * 1024 ** 3, r.randint(0, 4 * 1024 ** 3)
    L.append('mem %d %d %d %d %d %d %d' % (used, avail, cached, free, st, sused, st - sused))
    L.append('memp %d %d %d %d %d %d %d' % (used * 100 // total, avail * 100 // total, cached * 100 // total,
                                          free * 100 // total, 100, sused * 100 // st, (st - sused) * 100 // st))
    for mount, name, tot_ in (('/', 'root', 500 * 1024 ** 3), ('/home', 'home', 2 * 1024 ** 4), ('/boot', 'boot', 512 * 1024 ** 2)):
        u = r.randint(0, tot_)
        L.append('disk %s %s %d %d %d %d %d %d %d %d' % (mount, name, tot_, u, tot_ - u, u * 100 // tot_, 100 - u * 100 // tot_,
                                                         r.randint(0, 50 * 1024 ** 2), r.randint(0, 80 * 1024 ** 2), r.randint(0, 100)))
    ds, us = r.randint(0, 12 * 1024 ** 2), r.randint(0, 3 * 1024 ** 2)
    L.append('net %s 1 %d %d %d %d %d %d %d %d' % ('192.168.1.211', ds, 12 * 1024 ** 2, ds * (t + 1) * 7, us, 3 * 1024 ** 2,
                                                  us * (t + 1) * 5, 16 * 1024 ** 2, 4 * 1024 ** 2))
    for p in procs:
        if r.random() < 0.3:
            p[5] = round(r.random() * (100 if r.random() < 0.2 else 5), 1)
        p[6] = round(r.random() * 3, 4)
        p[4] = max(4096, p[4] + r.randint(-5, 5) * 4096)
        L.append('proc %d %d %s %d %d %.1f %.4f %d %d %s %s|%s' % tuple(p))
    return L


def fixture(name, opts, size=(40, 120), cores=8, nprocs=30, frames=6, seed=1, extra=None):
    r = random.Random(seed)
    procs = machine(r, cores, nprocs)
    L = ['# B1 fixture: %s' % name, 'size %d %d' % size]
    for k, v in opts:
        L.append('config %s %s' % (k, v))
    L += ['cpu_name Intel(R) Core(TM) i7-8700K CPU @ 3.70GHz' if cores != 3 else 'cpu_name c4m (libjs), 32-bit words',
          'cpu_hz 3.7 GHz', 'cores %d' % cores,
          'fields total user nice system idle iowait irq softirq steal guest guest_nice',
          'totalmem %d' % (16 * 1024 ** 3), 'swap 1', 'iface eth0', 'start']
    for t in range(frames):
        flags = ''
        if extra and t in extra and extra[t][0] == 'redraw':
            flags = ' redraw no_update'
        L.append('frame' + flags)
        if extra and t in extra:
            L += extra[t][1]
        L += frame_lines(r, cores, procs, t, opts)
        if r.random() < 0.15 and len(procs) > 5:
            procs.pop(r.randrange(2, len(procs)))
        L.append('end')
    open(os.path.join(OUT, name + '.fix'), 'w', encoding='utf-8', newline='\n').write('\n'.join(L) + '\n')


fixture('default', [])
fixture('small', [], size=(24, 80), cores=4)
fixture('big', [], size=(60, 200), cores=16, nprocs=60)
fixture('cores64', [], size=(50, 160), cores=64, nprocs=40)
fixture('tty', [('tty_mode', 'True')])
fixture('lowcolor', [('lowcolor', 'True')])
fixture('block', [('graph_symbol', 'block'), ('rounded_corners', 'False')])
fixture('tree', [('proc_tree', 'True')], nprocs=40)
fixture('treerev', [('proc_tree', 'True'), ('proc_reversed', 'True'), ('proc_sorting', 'memory')], nprocs=40)
fixture('filter', [('proc_filter', 'bash')])
fixture('sortname', [('proc_sorting', 'name'), ('proc_mem_bytes', 'False'), ('proc_cpu_graphs', 'False')])
fixture('meters', [('mem_graphs', 'False'), ('show_disks', 'True'), ('show_io_stat', 'False')])
fixture('iomode', [('io_mode', 'True')])
fixture('iocomb', [('io_mode', 'True'), ('io_graph_combined', 'True')])
fixture('layout', [('cpu_bottom', 'True'), ('proc_left', 'True'), ('mem_below_net', 'True'), ('swap_upload_download', 'True')])
fixture('boxes', [('shown_boxes', 'cpu proc')])
fixture('cpuonly', [('shown_boxes', 'cpu'), ('cpu_single_graph', 'True')])
fixture('fields', [('cpu_graph_upper', 'user'), ('cpu_graph_lower', 'system'), ('cpu_invert_lower', 'False')])
fixture('detailed', [('show_detailed', 'True'), ('detailed_pid', '4')], size=(50, 160), nprocs=30)
fixture('theme', [('color_theme', 'dracula')])
fixture('theme2', [('color_theme', 'nord'), ('theme_background', 'False')])
fixture('c4ix', [], size=(30, 100), cores=3, nprocs=12)
fixture('keys', [], frames=8, extra={2: ('', ['key down', 'key down']), 3: ('', ['key down']),
                                      5: ('', ['key page_down']), 6: ('', ['key end', 'key up'])})
fixture('resize', [], frames=6, extra={3: ('redraw', ['resize 30 90'])})
fixture('paused', [('pause_proc_list', 'True')])
