import os,sys
pid=sys.argv[1]; env=dict(x.split(b"=",1) for x in open(f"/proc/{pid}/environ","rb").read().split(b"\0") if b"=" in x)
for k in ("ACB_HOLDS","ACB_PROPS","ACB_HANGING","ACB_HOUSES","ACB_PLASTER","ACB_GRADE","ACB_SHADE","ACB_CONTACT","ACB_SHADOW","ACB_STREAKS","ACB_POTS"):
    if k in os.environ: env[k.encode()]=os.environ[k].encode()
G=(os.environ.get('ACB_GAME') or os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood'))
W=os.path.expanduser("~/.local/share/Steam/steamapps/common/Proton - Experimental/files/bin/wine")
a=["/usr/bin/nsenter","-t",pid,"-U","-m","--preserve-credentials","--wdns="+G,"--",W,G+"/ACBSP.exe","-uplay_steam_mode"]
os.execve(a[0],a,env)
