"""Drive the running WPF smoke session through the packaged stdio entry point."""
import json,sys,os,time,subprocess,base64
from pathlib import Path
assert os.environ['PS_PIPE_TEST']=='test'
root=Path(sys.executable).parent.parent
proc=subprocess.Popen([sys.executable,'-I','-B',str(root/'plugin/server.py')],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,encoding='utf8')
def request(method,**params):
 proc.stdin.write(json.dumps(dict(jsonrpc='2.0',id=1,method=method,params=params))+'\n')
 proc.stdin.flush()
 return json.loads(proc.stdout.readline())['result']
def call(op,stale=False,**args):
 for i in range(10):
  res=request('tools/call',name='planetary09_'+op,arguments=args)
  txt=res['content'][0]['text']
  if not res['isError'] or 'unavailable' not in txt:break
  time.sleep(.15)
 if stale:
  assert res['isError'] and 'Stale' in txt,txt
  return
 assert not res['isError'],(op,txt)
 if op=='db_preview':assert base64.b64decode(res['content'][1]['data']).startswith(b'\x89PNG')
 return json.loads(txt)
try:
 request('initialize')
 assert len(request('tools/list')['tools'])==72
 assert call('ping')['message']=='PONG'
 def tag():
  s=call('db_status')
  return dict(image_id=s['image_id'],revision=s['revision'])
 old=tag()
 call('rotation',action='set',angle_degrees=-12.25,**old)
 call('rotation',stale=True,action='reset',**old)
 call('rotation',action='reset',**tag())
 call('db_set',tool='burn',mode='balanced',opacity=1.5,mix=60,chroma=100,**tag())
 pts=[[.4,.4],[.6,.6]]
 assert call('db_stroke',points=pts,**tag())['strokes']==1
 call('db_preview',share='send_png_to_client',view='mask',**tag())
 call('db_erase',points=pts,**tag())
 assert call('db_undo',**tag())['strokes']==1
 assert call('db_reset',scope='all',**tag())['strokes']==0
 print('Windows named pipe, ping, revisions, rotation, mask, erase, undo and reset OK')
finally:proc.kill()
