"""Run one local offline texture operation with the same interlock as the lab."""
import fcntl
import os
from pathlib import Path
import signal
import stat
import subprocess
import sys

BLOCKERS = r'ACBSP\.exe|ACRSP\.exe|test\.exe|probe\.exe|strandtest\.exe'
COMMANDS = {'stream':'../tests/stream_lab.py', 'gaps':'../tests/gap_lab.py', 'matrix':'../tests/pack_matrix.py', 'summary':'../tests/matrix_summary.py',
            'retention':'../tests/mip_retention.py','architecture':'architecture_extra.py',
            'build':'material_batch.py', 'check':'check_material_pack.py',
            'sample':'material_view.py', 'bundle':'material_bundle.py',
            'roundtrip':'../tests/pack_roundtrip.py','module':'next.py',
            'prepare':'../tests/test_lab.py','cpu':'../tests/cpu.sh',
            'film':'../tests/film_lab.py','film-summary':'../tests/film_summary.py'}


def idle():
    # A nested Codex PID namespace only sees the worker, not a game
    # launched on the desktop. An empty pgrep there cannot certify idle.
    if Path('/proc/1/comm').read_text().strip()=='codex':
        return False
    return subprocess.run(['pgrep','-ix',BLOCKERS],stdout=subprocess.DEVNULL).returncode == 1


def stop_child(p):
    # This process group belongs to the single, freshly started child.
    if p.poll() is not None:
        return
    try:
        os.killpg(p.pid,signal.SIGTERM)
        p.wait(timeout=4)
    except ProcessLookupError:
        pass
    except subprocess.TimeoutExpired:
        os.killpg(p.pid,signal.SIGKILL)
        p.wait()


def main(argv):
    if not argv or argv[0] not in COMMANDS:
        sys.exit('Expected operation: '+', '.join(COMMANDS))
    program=(Path(__file__).resolve().parent/COMMANDS[argv[0]]).resolve()
    if not program.is_file():
        sys.exit('Operation unavailable')
    fd=os.open('/tmp/acb-heavy.lock',os.O_RDWR|os.O_CREAT|os.O_NOFOLLOW|os.O_CLOEXEC,0o600)
    try:
        st=os.fstat(fd)
        if not stat.S_ISREG(st.st_mode) or st.st_uid!=os.getuid() or st.st_nlink!=1:
            return 75
        try:fcntl.flock(fd,fcntl.LOCK_EX|fcntl.LOCK_NB)
        except BlockingIOError:return 75
        if not idle():return 75
        env=dict(os.environ,OPENBLAS_NUM_THREADS='1',OMP_NUM_THREADS='1',MKL_NUM_THREADS='1')
        if argv[0]=='gaps':env['ACB_GAP_GUARD']='active'
        if argv[0]=='stream':env['ACB_STREAM_GUARD']='active'
        if argv[0]=='matrix':env['ACB_MATRIX_GUARD']='active'
        if argv[0] in ('film','film-summary'):env['ACB_FILM_GUARD']='active'
        runner=['bash'] if argv[0]=='cpu' else [sys.executable,'-I','-B']
        p=subprocess.Popen(['nice','-n','15',*runner,str(program),*argv[1:]],
                           env=env,start_new_session=True)
        try:
            while True:
                try:return p.wait(timeout=.5)
                except subprocess.TimeoutExpired:
                    if not idle():return 75
        finally:stop_child(p)
    finally:os.close(fd)


if __name__=='__main__':
    signal.signal(signal.SIGTERM,lambda *_:sys.exit(75))
    sys.exit(main(sys.argv[1:]))
