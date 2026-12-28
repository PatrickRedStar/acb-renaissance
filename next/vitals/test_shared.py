"""Build the whole module and look for file variables declared twice: C silently makes one of them, whatever they were meant for."""
from pathlib import Path
import contextlib,io,os,re,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tools'))
import next as tool
AHEAD={'cgR','cgB','skF','skTod','smF','fdH','fdC','fdFar','fdLast'}      # declared ahead of their own header
def shared(layers):
    with tempfile.TemporaryDirectory() as t, contextlib.redirect_stdout(io.StringIO()):
        g=tool.build(Path(t)/'b',layers)
        tree=subprocess.run(['clang','--target=i686-pc-windows-gnu','-isystem',os.environ['MINGW_INC'],'-O2','-msse2','-ffreestanding','-w','-fsyntax-only','-fno-color-diagnostics',
                             *tool.FLAGS,'-Xclang','-ast-dump','blades.c'],cwd=g,stdout=subprocess.PIPE,text=True,check=True).stdout
    names=re.findall(r"^[|`]-VarDecl \S+ prev \S+ .*? (\w+) '[^\n]* static",tree,re.M)
    assert AHEAD<=set(names),names      # the pattern still reads this compiler's output
    return set(names)-AHEAD
assert shared([l for l in tool.LAYERS if l!='vitals'])=={'nwc'}      # the crash of builds 11 and 12c
assert not shared(tool.LAYERS)
print('no shared variables')
