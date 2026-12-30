"""online.py [журнал] : 0, если Ubisoft Connect на связи. Запуск игры между «Ownership connection lost» и восстановлением вешает Connect до его перезапуска (28.12 14:43, 29.12 01:59)"""
import sys,os
D=os.path.expanduser('~/.local/share/Steam/steamapps/compatdata/48190/pfx/drive_c/Program Files (x86)/Ubisoft/Ubisoft Game Launcher/logs/launcher_log.txt')
def ok(t): return t.rfind('OwnershipSaveToCache.cpp')>=t.rfind('Ownership connection lost,')      # эта строка появляется при каждом новом входе
if __name__=='__main__':
    L='x Ownership connection lost, x\n'; B='x OwnershipSaveToCache.cpp x\n'; assert ok('') and ok(B) and not ok(B+L) and ok(B+L+B)
    sys.exit(not ok(open(sys.argv[1] if len(sys.argv)>1 else D,errors='replace').read()))
