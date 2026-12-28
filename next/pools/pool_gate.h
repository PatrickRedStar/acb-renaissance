/* Reflect only in open water. The game's puddles (kind 2) are nearly matt mud, and a mirror there read as a reflection on
   dry paving, so the game draws them itself. GEN_Water_01A_DiffuseMap is a thin film it lays over dry streets: the whole
   street mirrored. River and sea have no such film. ACB_WET_ALL=1 brings all those reflections back. */
static int poolReal(int kind,DWORD used,const DWORD *key) {
    return kind==1 && !((used>>1&1) && key[1]==0x3a3a7777u);
}

static int poolEverywhere(void) {
    static int on=-1;
    if(on<0) { char v[4]; DWORD n=GetEnvironmentVariableA("ACB_WET_ALL",v,sizeof(v)); on=n==1 && v[0]=='1'; Log("POOL everywhere=%d",on); }
    return on;
}
