import os,sys,stat,shutil,json,tomllib,re,fcntl,hashlib,ctypes,subprocess,tempfile,uuid
from pathlib import Path
kit=Path(__file__).resolve().parent
payload=kit/'connector'
runtime=Path(sys.executable).parent.parent
name='planetary-studio-mcp'
market='planetary-local'
key=name+'@'+market
version='1.0.0'
entry=dict(name=name,source=dict(source='local',path='./.codex/plugins/'+name),policy=dict(installation='AVAILABLE',authentication='ON_INSTALL'),category='Productivity')
section='[plugins."'+key+'"]'
def check(b,s='Configurazione non standard. Operazione interrotta.'):
 if not b: raise ValueError(s)
def safe(p):
 for a in [*reversed(p.parents),p]:
  check(not a.is_symlink(),'Collegamento simbolico non consentito.')
 if p.exists():
  check(p.stat().st_uid==os.getuid() and (p.is_dir() or p.is_file() and p.stat().st_nlink==1))
def digest(p):
 if not p.exists():return None
 h=hashlib.sha256()
 for a in sorted(p.rglob('*')) if p.is_dir() else [p]:
  st=a.lstat();check(st.st_uid==os.getuid() and (stat.S_ISDIR(st.st_mode) or stat.S_ISREG(st.st_mode) and st.st_nlink==1))
  if stat.S_ISREG(st.st_mode):
   h.update(str(a.relative_to(p)).encode()+b'\0'+hashlib.sha256(a.read_bytes()).digest())
 return h.hexdigest()
def pairs(items):
 d=dict(items);check(len(d)==len(items));return d
def catalog(s,on):
 d=json.loads(s,object_pairs_hook=pairs) if s else dict(name=market,interface=dict(displayName='Planetary Local'),plugins=[])
 check(d.get('name')==market,'Il catalogo locale appartiene a un altro marketplace. Nessuna modifica.')
 items=d['plugins']; check(isinstance(items,list))
 mine=[i for i in items if i['name']==name];check(len(mine)<=1)
 if mine:check(mine[0]['source']==entry['source'],'Origine del plugin diversa. Nessuna modifica.')
 if bool(mine)==on:return s,bool(mine)
 if not s:
  items.append(entry)
  return json.dumps(d,ensure_ascii=False,indent=2)+'\n',False
 # Edit only the target array element and its separator. Verify the parsed result.
 marks=list(re.finditer(r'"plugins"\s*:\s*\[',s));check(len(marks)==1)
 start=marks[0].end();pos=start;spans=[]
 for i,obj in enumerate(items):
  sep=re.match(r'\s*,\s*' if i else r'\s*',s[pos:]);check(sep)
  pos+=sep.end();v,end=json.JSONDecoder().raw_decode(s,pos);check(v==obj)
  spans.append((pos,end));pos=end
 if on:
  new=s[:pos]+(', ' if items else '')+json.dumps(entry)+s[pos:]
  items.append(entry)
 else:
  i=items.index(mine[0]);left,right=spans[i]
  if i:left=spans[i-1][1]
  elif len(items)>1:right=spans[1][0]
  new=s[:left]+s[right:];items.pop(i)
 check(json.loads(new)==d)
 return new,bool(mine)
def config(s,on):
 d=tomllib.loads(s);plugins=d.get('plugins',{});old=plugins.get(key)
 if old is None:
  new=s+('' if not s or s.endswith('\n') else '\n')+section+'\nenabled = true\n' if on else s
 else:
  check(isinstance(old.get('enabled'),bool))
  m=re.search(r'(?m)^\[plugins\."planetary-studio-mcp@planetary-local"\][ \t]*\r?\n[ \t]*enabled[ \t]*=[ \t]*(true|false)[ \t]*(?:\r?\n|$)',s)
  check(m)
  if on:new=s[:m.start(1)]+'true'+s[m.end(1):]
  else:
   check(len(old)==1,'Opzioni personalizzate presenti. Nessuna modifica.')
   new=s[:m.start()]+s[m.end():]
 if on:d.setdefault('plugins',{})[key]={**(old or {}),'enabled':True}
 else:
  plugins.pop(key,None)
  if not plugins and 'plugins' not in tomllib.loads(new):d.pop('plugins',None)
 check(tomllib.loads(new)==d)
 return new,old
def prepare(dst):
 shutil.copytree(payload,dst)
 rt=dst/'runtime';(rt/'bin').mkdir(parents=True)
 shutil.copy2(runtime/'bin/python3.12',rt/'bin/python3.12')
 lib=runtime/'lib/python3.12';out=rt/'lib/python3.12';out.mkdir(parents=True)
 for f in [*lib.glob('*.py'),lib/'LICENSE.txt']:shutil.copy2(f,out)
 for folder in ['collections','encodings','json','re','importlib','urllib','email','http','logging','concurrent']:
  shutil.copytree(lib/folder,out/folder,ignore=shutil.ignore_patterns('__pycache__'))
 dyn=out/'lib-dynload';dyn.mkdir()
 for f in (lib/'lib-dynload').glob('*.so'):
  if f.name.split('.')[0] in '_json _socket math select array _struct binascii _blake2 _hashlib _sha2 _sha1 _md5 _sha3 _random _bisect _datetime _posixsubprocess fcntl'.split():shutil.copy2(f,dyn)
 launcher(dst,dst)
def launcher(dst,root):
 cfg=dst/'mcp.json';d=json.loads((payload/'mcp.json').read_bytes());m=d['mcpServers']['planetary-mcp09']
 check(root.is_absolute())
 m['command']=str(root/'runtime/bin/python3.12')
 m['args']=['-S','-I','-B',str(root/'server.py')]
 cfg.write_text(json.dumps(d)+'\n')
def tools(path):
 m=json.loads((path/'mcp.json').read_bytes())['mcpServers']['planetary-mcp09']
 args=[m['command'],*m['args']]
 q=''.join(json.dumps(dict(jsonrpc='2.0',id=i,method=method,params={}))+'\n' for i,method in enumerate(['initialize','ping','tools/list'],1))
 lines=subprocess.check_output(args,input=q,text=True,timeout=10,cwd='/',env={'PATH':'/usr/bin:/bin','HOME':str(Path.home())}).splitlines()
 hello,pong,listing=map(json.loads,lines)
 check(hello['result']['serverInfo']['name']=='planetary-mcp09' and pong['result']=={})
 return listing['result']['tools']
def swap(a,b):
 fn=ctypes.CDLL(None,use_errno=True).renamex_np
 if fn(os.fsencode(a),os.fsencode(b),2):raise OSError(ctypes.get_errno(),'Scambio atomico non riuscito')
def targets(home):
 src=home/'.codex/plugins'/name;cache=src.parent/'cache'/market/name/version
 mp=home/'.agents/plugins/marketplace.json';cfg=home/'.codex/config.toml'
 return [src,cache,mp,cfg]
def inspect(home,on):
 paths=targets(home);src,cache,mp,cfg=paths
 for p in paths:safe(p)
 check(not cache.parent.exists() or all(a.name in (version,'.DS_Store') for a in cache.parent.iterdir()),'Altra versione nella cache. Nessuna modifica.')
 before=[digest(p) for p in paths]
 versions=[]
 for p in paths[:2]:
  if p.exists():
   info=json.loads((p/'.codex-plugin/plugin.json').read_bytes())
   check(info['name']==name and info['version']==version,'Identità o versione inattesa. Nessuna modifica.')
   versions.append(info['version'])
 check(not mp.exists() or mp.stat().st_size>0)
 a,b=[p.read_bytes().decode() if p.exists() else '' for p in paths[2:]]
 ma,registered=catalog(a,on);co,old=config(b,on)
 ready=registered and old and old['enabled'] and len(versions)==2 and before[0]==before[1]
 state='Registrato' if ready else 'Parziale o disattivato' if registered or old or versions else 'Assente'
 if versions:state+=' · '+versions[0]
 if ready:state+=' · '+('runtime incluso' if (src/'runtime/bin/python3.12').exists() else 'runtime di sistema')
 if ready and (src/'runtime/bin/python3.12').exists():
  cmd=json.loads((src/'mcp.json').read_bytes())['mcpServers']['planetary-mcp09']['command']
  state+=' · avvio diretto' if cmd==str(src/'runtime/bin/python3.12') else ' · aggiornamento richiesto'
 return paths,before,[ma,co],state
def manage(home,action,fail=0):
 check(action in ('status','install','update','remove'))
 on=action!='remove'
 root=home/'Library/Application Support/Planetary Studio/Plugin Backups';safe(root)
 if action=='status':
  if (root/'pending').exists():return 'Ripristino necessario · ripeti l’operazione'
  return inspect(home,True)[3]
 root.mkdir(mode=0o700,parents=True,exist_ok=True)
 lock=root/'lock';safe(lock)
 with lock.open('a') as fd:
  fcntl.flock(fd,fcntl.LOCK_EX|fcntl.LOCK_NB)
  pending=root/'pending';safe(pending)
  def recover():
   record=json.loads(pending.read_bytes());tag=record['id'];check(re.fullmatch('[a-f0-9]{32}',tag))
   backup=root/tag;safe(backup)
   paths=targets(home)
   for i,old,new in reversed(record['changes']):
    p=paths[i];prev=backup/str(i);safe(p);safe(prev)
    if digest(p)==old:continue
    check(digest(p)==new,'Modifica concorrente. Backup conservato in '+str(backup))
    if old is None:p.rename(prev)
    else:
     check(digest(prev)==old)
     if new is None:prev.rename(p)
     else:swap(p,prev)
   pending.unlink()
  if pending.exists():recover()
  paths,before,docs,state=inspect(home,on)
  if not on and state=='Assente':return 'Già assente'
  with tempfile.TemporaryDirectory(dir=root) as work:
   work=Path(work)
   if on:
    prepare(work/'0');expected=tools(work/'0');check(len(expected)==72)
    # Both registry copies point to the persistent source, independent of cache rotation.
    launcher(work/'0',paths[0]);shutil.copytree(work/'0',work/'1')
    planned=digest(work/'0')
   for i,doc in enumerate(docs,2):
    if doc or before[i] is not None:(work/str(i)).write_bytes(doc.encode())
   changes=[]
   for i,p in enumerate(paths):
    new=digest(work/str(i))
    if new!=before[i]:changes.append((i,before[i],new))
   if not changes:return 'Già aggiornato · '+state
   tag=uuid.uuid4().hex;backup=root/tag;backup.mkdir(mode=0o700)
   for i,old,new in changes:
    p=paths[i];p.parent.mkdir(parents=True,exist_ok=True);safe(p)
    if new is not None:
     if old and p.is_file():os.chmod(work/str(i),stat.S_IMODE(p.stat().st_mode))
     (work/str(i)).rename(backup/str(i))
   (work/'journal').write_text(json.dumps(dict(id=tag,changes=changes)))
   (work/'journal').rename(pending)
   try:
    for count,(i,old,new) in enumerate(changes,1):
     p=paths[i];prev=backup/str(i);safe(p);check(digest(p)==old,'Configurazione cambiata. Riprovare.')
     if old is None:prev.rename(p)
     elif new is None:p.rename(prev)
     else:swap(p,prev)
     if count==fail:raise RuntimeError('rollback test')
    result=inspect(home,on)[3];check(result.startswith('Registrato' if on else 'Assente'))
    if on:
     check(digest(paths[0])==planned and digest(paths[1])==planned)
     check(tools(paths[1])==expected,'Avvio MCP non riuscito.')
    pending.rename(backup/'manifest.json')
   except BaseException:
    recover();raise
   return result+'\nBackup locale · '+str(backup)
if __name__=='__main__':
 os.umask(0o077)
 try:print(manage(Path.home(),sys.argv[1]))
 except Exception as e: print('Operazione interrotta. '+str(e));sys.exit(1)
