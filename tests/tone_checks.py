"""Launch offline post-compression measurements under the shared game interlock."""
from pathlib import Path
import os
import sys

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/'tools'))
import pack_guard


if __name__=='__main__':
    os.environ['ROME_TONE_GUARD']='active'
    pack_guard.COMMANDS={n:str(HERE/(n+'.py')) for n in
                        ('tone_selection','tone_review','tone_detail','profile_evidence','atlas_evidence','atlas_draws','atlas_rebuild','atlas_slots','zinc_calls','zinc_fit','zinc_view','trim_calls','moulding_view',
                         'trim_sweep','trim_fit','trim_motion','road_lab','road_route','road_fade','ember','relit','relit_stage')}
    sys.exit(pack_guard.main(sys.argv[1:]))
