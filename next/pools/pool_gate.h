/* Reflect only where the game itself has water. Its puddles keep their water mask, a puddle SpecularMap, in the
   third slot. GEN_Water_01A_DiffuseMap is a thin film the game lays over dry streets, with no puddle mask in that slot:
   the whole street mirrored. River and sea have no such film. ACB_WET_ALL=1 brings those reflections back. */
static int poolReal(int kind,DWORD used,const DWORD *key) {
    if(kind==1) return !((used>>1&1) && key[1]==0x3a3a7777u);
    if(used>>2&1) for(UINT i=0;i<sizeof(WETK)/sizeof(*WETK);i++) if(WETK[i].p && WETK[i].k==key[2]) return 1;
    return 0;
}

static int poolEverywhere(void) {
    static int on=-1;
    if(on<0) { char v[4]; DWORD n=GetEnvironmentVariableA("ACB_WET_ALL",v,sizeof(v)); on=n==1 && v[0]=='1'; Log("POOL everywhere=%d",on); }
    return on;
}
