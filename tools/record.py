"""Read the current D3D9 ring without requesting probes or taking screenshots."""
import argparse
from pathlib import Path
import os, signal, sys, time
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'diagnostics'))
from d3d9.trace9 import DEFAULT_GAME,Reader

def record(game,out,seconds):
    from engine_archive import FrameArchive
    if out.is_relative_to(ROOT) or out.is_relative_to(game):
        raise ValueError('Store recordings outside the game and repository')
    source=game/'acbw.bin'
    if source.is_symlink(): raise ValueError('Unexpected symlink')
    def live():
        r=Reader(source)
        try:
            h=r._header()
            if not h or not h[4]: raise ValueError('No valid presentation data')
            return h[2],h[4]
        finally:r.close()
    session,frame=live()
    out.mkdir(mode=0o700,parents=True,exist_ok=False)
    running=True
    def finish(*_):
        nonlocal running
        running=False
    for sig in (signal.SIGINT, signal.SIGTERM): signal.signal(sig,finish)
    # Include the existing tail of this run. Later archive batches skip IDs
    # already read. End on game restart or when Present has stopped for 15 s.
    writer=FrameArchive(out,source,0)
    end=time.monotonic()+seconds
    last=time.monotonic()
    try:
        while running and time.monotonic()<end:
            time.sleep(1)
            key,now=live()
            if key!=session:break
            if now!=frame:frame,last=now,time.monotonic()
            if time.monotonic()-last>15:break
            if not writer.thread.is_alive():raise RuntimeError('Archive writer stopped')
    finally:
        writer.close()
    if not writer.stats.get('frames'):raise ValueError('No frames archived')
    print('Archived',writer.stats['frames'],'frames. Missing',writer.stats['missing'],'Diagnostic',writer.stats['diagnostic'])
if __name__=='__main__':
    os.umask(0o077)
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--game',type=Path,default=DEFAULT_GAME)
    cli.add_argument('--out',type=Path,required=True)
    cli.add_argument('--seconds',type=int,default=180)
    args=cli.parse_args()
    if not 1<=args.seconds<=3600:cli.error('Duration must be between 1 and 3600 seconds')
    try:record(args.game.resolve(),args.out.resolve(),args.seconds)
    except (RuntimeError, ValueError, OSError) as exc:cli.exit(2,str(exc)+'\n')
