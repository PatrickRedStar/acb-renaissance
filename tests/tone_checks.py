"""Launch offline post-compression measurements under the shared game interlock."""
from pathlib import Path
import sys

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/'tools'))
import pack_guard


if __name__=='__main__':
    pack_guard.COMMANDS={n:str(HERE/(n+'.py')) for n in
                        ('tone_selection','tone_review','tone_detail','profile_evidence','atlas_evidence','atlas_draws','atlas_rebuild','atlas_slots')}
    sys.exit(pack_guard.main(sys.argv[1:]))
