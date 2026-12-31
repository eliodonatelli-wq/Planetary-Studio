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
seen=set()
def call(op,stale=False,reject=None,**args):
 seen.add(op)
 for i in range(10):
  res=request('tools/call',name='planetary09_'+op,arguments=args)
  txt=res['content'][0]['text']
  if not res['isError'] or 'unavailable' not in txt:break
  time.sleep(.15)
 if reject:
  assert res['isError'] and reject in txt,(op,txt)
  return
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
 call('status');call('folders');assert 'planet.ser' in call('files')['files']
 call('import',source='moon',reject='Pinned')
 call('cancel',reject='No stack')
 call('open_path',path='planet.ser',replace='replace_unedited')
 call('save_stack',format='png',reject='No stack')
 call('target',target='planet');call('bayer',pattern='mono')
 call('seek',frame=1);call('preview',view='next');call('quality',rank=0);call('pick_rank',rank=1)
 call('mode',mode='manual');call('alignment',alignment='global');call('scale',scale='native')
 call('pixfrac',percent=78);call('percent',percent=70);call('auto_pick');call('count',count=24)
 call('rejections');call('rejection_frame',frame=2)
 call('calculate',intent='configured')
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
 call('details');call('color');call('sharpening',action='get')
 call('set_rotation',angle='90');call('set_rotation',angle='0')
 def edit(op,**kw):return call(op,**tag(),**kw)
 edit('rgb_align',action='auto')
 edit('deconvolution',method='wiener',radius_px=1)
 edit('bands',algorithm='gaussian')
 for band in ['fine','medium','coarse']:edit(band,**{'gain_'+band:5})
 edit('clahe',intensity=2);edit('denoise',mode='off');edit('final',amount=1);edit('orton',orton_intensity=2)
 edit('mask',x=48,y=48,rx=30,ry=30);edit('clear_mask')
 edit('reset',group='all_details');edit('restore')
 edit('image',view='current',share='send_png_to_client')
 edit('global_color',temperature=1);edit('reference',source='off')
 edit('mixer',band='red',hue=1);edit('curve',channel='red')
 edit('selection',action='add',kind='automatic');edit('sample_color',x=.5,y=.5)
 edit('selective',enabled=True);edit('brush',action='subtract',points=pts)
 edit('color_map',view='selection',share='send_png_to_client')
 edit('analyze_families');edit('families',amount=70);edit('family',family=1,hue=1)
 edit('levels',gamma=1);edit('tone',contrast=2);edit('finish_color',saturation=1)
 edit('auto_levels');edit('pick_white',x=.5,y=.5);edit('histogram')
 edit('color_reset',group='all_color');edit('color_undo')
 edit('export_path',path='result.png',kind='finished')
 assert len(seen)==72,seen
 print('72 MCP routes via stdio and named pipe, including 3 expected guard rejections')
 print('Windows named pipe, ping, revisions, rotation, mask, erase, undo and reset OK')
finally:proc.kill()
