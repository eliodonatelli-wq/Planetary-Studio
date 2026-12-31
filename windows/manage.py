import sys,json,shutil,tempfile,os,uuid
from pathlib import Path
base=Path(__file__).resolve().parent
name='planetary-studio-mcp'
entry={'name':name,'source':{'source':'local','path':'./.codex/plugins/'+name},'policy':{'installation':'AVAILABLE','authentication':'ON_INSTALL'},'category':'Productivity'}
def manage(home,action):
 dst=home/'.codex/plugins'/name;market=home/'.agents/plugins/marketplace.json'
 for path in (dst,market):
  for f in [path,*path.parents]:
   if f.is_symlink() or f.is_junction():raise ValueError('Linked location. No changes.')
 prior=market.read_bytes() if market.exists() else None
 doc=json.loads(prior) if prior else dict(name='planetary-local',interface={'displayName':'Planetary Local'},plugins=[])
 if doc['name']!='planetary-local':raise ValueError('Another catalog is present')
 matches=[x for x in doc['plugins'] if x['name']==name]
 if matches not in ([],[entry]) or dst.exists() and not (dst/'.ps1961').is_file():raise ValueError('Unrecognized plugin. No changes.')
 if action=='remove' and not matches and not dst.exists():return
 storage=home/'AppData/Local/PlanetaryStudio/Backups'/uuid.uuid4().hex;storage.mkdir(parents=True)
 if prior is not None:(storage/'marketplace.json').write_bytes(prior)
 market.parent.mkdir(parents=True,exist_ok=True);dst.parent.mkdir(parents=True,exist_ok=True)
 with tempfile.TemporaryDirectory(dir=dst.parent) as tmp:
  staging=Path(tmp)/'new'
  if action=='install':
   shutil.copytree(base/'plugin',staging)
   shutil.copytree(base/'runtime',staging/'runtime',ignore=shutil.ignore_patterns('analysis'))
   (staging/'.codex-plugin').mkdir()
   shutil.copy2(staging/'plugin.json',staging/'.codex-plugin/plugin.json')
   (staging/'.ps1961').touch()
   (staging/'mcp.json').write_text(json.dumps({'mcpServers':{'planetary-mcp09':dict(type='stdio',command=str(dst/'runtime/python.exe'),args=['-I','-B',str(dst/'server.py')])}}),'utf-8')
   if not matches:doc['plugins'].append(entry)
  elif matches:doc['plugins'].remove(entry)
  target=market.with_name(uuid.uuid4().hex+'.tmp')
  target.write_text(json.dumps(doc,ensure_ascii=False,indent=2),'utf-8')
  if (market.read_bytes() if market.exists() else None)!=prior:raise ValueError('Catalog changed during update')
  old=storage/'previous'
  if dst.exists():dst.rename(old)
  try:
   if action=='install':staging.rename(dst)
   os.replace(target,market)
  except Exception:
   if dst.exists():dst.rename(staging)
   if old.exists():old.rename(dst)
   raise
 print(storage)
if __name__=='__main__':
 assert sys.argv[1] in ('install','remove')
 manage(Path.home(),sys.argv[1])
