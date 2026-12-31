"""Private, per-user Windows plugin manager. No registry or network access."""
import sys,json,shutil,tempfile,os,uuid,tomllib,re,subprocess
from pathlib import Path
base=Path(__file__).resolve().parent
name='planetary-studio-mcp'
key=name+'@planetary-local'
entry={'name':name,'source':{'source':'local','path':'./.codex/plugins/'+name},'policy':{'installation':'AVAILABLE','authentication':'ON_INSTALL'},'category':'Productivity'}
def safe(path):
 for f in (path,*path.parents):
  if f.is_symlink() or f.is_junction():raise ValueError('Linked location. No changes.')
def config(old,on):
 data=tomllib.loads(old);plugins=data.get('plugins',{})
 if key in plugins:
  m=re.search(r'(?m)^\[plugins\."planetary-studio-mcp@planetary-local"\][ \t]*\r?\n[ \t]*enabled[ \t]*=[ \t]*(true|false)[ \t]*(?:\r?\n|$)',old)
  if not m or set(plugins[key])!={'enabled'}:raise ValueError('Custom plugin configuration. No changes.')
  text=old[:m.start(1)]+'true'+old[m.end(1):] if on else old[:m.start()]+old[m.end():]
 elif on:text=old+('' if not old or old.endswith('\n') else '\n')+'[plugins."'+key+'"]\nenabled = true\n'
 else:text=old
 expected=tomllib.loads(text)
 if on:data.setdefault('plugins',{})[key]={'enabled':True}
 else:
  plugins.pop(key,None)
  if not plugins and 'plugins' not in expected:data.pop('plugins',None)
 if data!=expected:raise ValueError('Unexpected configuration. No changes.')
 return text
def verify(path):
 m=json.loads((path/'mcp.json').read_bytes())['mcpServers']['planetary-mcp09']
 reply=subprocess.check_output([m['command'],*m['args']],input=b'{"id":1,"jsonrpc":"2.0","method":"tools/list"}\n',timeout=15,creationflags=subprocess.CREATE_NO_WINDOW)
 if len(json.loads(reply)['result']['tools'])!=72:raise ValueError('Invalid tool inventory')
def manage(home,action,fail=0):
 if action not in ('status','install','update','remove'):raise ValueError(action)
 dst=home/'.codex/plugins'/name;cache=dst.parent/'cache/planetary-local'/name/'1.0.0'
 market=home/'.agents/plugins/marketplace.json';cfg=home/'.codex/config.toml'
 storage=home/'AppData/Local/PlanetaryStudio/Backups'/uuid.uuid4().hex
 for p in (dst,cache,market,cfg,storage):safe(p)
 if cache.parent.exists() and any(p!=cache for p in cache.parent.iterdir()):raise ValueError('Another plugin version exists.')
 for p in (dst,cache):
  if p.exists():
   if not (p/'.ps1961').is_file():raise ValueError('Unrecognized plugin. No changes.')
   for a in p.rglob('*'):
    if a.is_symlink() or a.is_junction():raise ValueError('Linked file in plugin')
 old=[p.read_bytes() if p.exists() else None for p in (market,cfg)]
 doc=json.loads(old[0]) if old[0] is not None else dict(name='planetary-local',interface={'displayName':'Planetary Local'},plugins=[])
 if doc['name']!='planetary-local':raise ValueError('Another catalog is present')
 matches=[x for x in doc['plugins'] if x['name']==name]
 if matches not in ([],[entry]):raise ValueError('Conflicting plugin registration')
 text=(old[1] or b'').decode('utf-8')
 enabled=tomllib.loads(text).get('plugins',{}).get(key,{}).get('enabled')
 ready=matches and dst.exists() and cache.exists() and enabled
 absent=not matches and not dst.exists() and not cache.exists() and enabled is None
 if action=='status':print('Registered 1.0.0' if ready else 'Absent' if absent else 'Incomplete');return
 on=action!='remove'
 if not on and absent:print('Already absent');return
 updated=config(text,on)
 if on and not matches:doc['plugins'].append(entry)
 if not on and matches:doc['plugins'].remove(entry)
 storage.mkdir(parents=True)
 with tempfile.TemporaryDirectory(dir=storage) as tmp:
  staging=Path(tmp)/'new';plan=[]
  if on:
   shutil.copytree(base/'plugin',staging)
   shutil.copytree(base/'runtime',staging/'runtime',ignore=shutil.ignore_patterns('analysis'))
   (staging/'.codex-plugin').mkdir()
   shutil.copy2(staging/'plugin.json',staging/'.codex-plugin/plugin.json')
   (staging/'.ps1961').touch()
   (staging/'mcp.json').write_text(json.dumps({'mcpServers':{'planetary-mcp09':dict(type='stdio',command=str(dst/'runtime/python.exe'),args=['-I','-B',str(dst/'server.py')])}}),'utf-8')
   shutil.copytree(staging,Path(tmp)/'cache')
  plan=[(dst,staging),(cache,Path(tmp)/'cache')]
  for i,(p,v) in enumerate(((market,json.dumps(doc,ensure_ascii=False,indent=2).encode()),(cfg,updated.encode()))):
   if (i==0 and bool(matches)==on) or v==old[i] or (not v and old[i] is None):continue
   temp=Path(tmp)/p.name;temp.write_bytes(v);plan.append((p,temp))
  done=[]
  try:
   for i,(p,new) in enumerate(plan):
    safe(p);p.parent.mkdir(parents=True,exist_ok=True)
    if p in (market,cfg) and (p.read_bytes() if p.exists() else None)!=old[int(p==cfg)]:raise ValueError('Configuration changed')
    prev=storage/('source' if p==dst else 'cache' if p==cache else p.name)
    if p.exists():
     if p.is_file():shutil.copy2(p,prev)
     else:p.rename(prev)
    done.append((p,prev,new))
    if new.exists():os.replace(new,p)
    if fail==i+1:raise RuntimeError('Test rollback')
   if on:verify(cache)
  except BaseException:
   for p,prev,new in reversed(done):
    if p.is_dir():p.rename(new)
    elif p.exists() and not prev.exists():p.unlink()
    if prev.exists():os.replace(prev,p)
   raise
 print(storage)
if __name__=='__main__':manage(Path.home(),sys.argv[1])
