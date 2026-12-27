/* Only the tracked puddle with the verified texture set. The third slot
   can hold an unrelated texture if the original shader does not read it. */
static int poolAdjust(float k[7][4],int kind,int tracked,DWORD used,const DWORD *key) {
    if(kind!=2 || !tracked || (used&7u)!=7u ||
       key[0]!=0x09300ea9u || key[1]!=0xf0b2b110u || key[2]!=0xaea32aa1u)
        return 0;
    k[5][0]=.025f;
    return 1;
}

static void poolNote(int adjusted,UINT faces,HRESULT state,HRESULT draw) {
    static int logged;
    if(logged || !adjusted || !faces || FAILED(state) || FAILED(draw)) return;
    logged=1;
    Log("POOL draw=1 frame=%d faces=%d",frameNo,(int)faces);
}
