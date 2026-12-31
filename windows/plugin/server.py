import os,sys,json,ctypes,hashlib,base64,math
from pathlib import Path
here=Path(__file__).resolve().parent
tools=json.loads((here/'tools.json').read_text('utf-8'))
schemas={t['name']:t['inputSchema'] for t in tools}
def validate(v,d):
 t=d['type']
 if t=='object':
  if type(v)!=dict or not set(d.get('required',[]))<=v.keys()<=d['properties'].keys() or len(v)<d.get('minProperties',0): raise ValueError('Invalid arguments')
  for k,x in v.items():validate(x,d['properties'][k])
 elif t=='array':
  if type(v)!=list or not d.get('minItems',0)<=len(v)<=d.get('maxItems',4096):raise ValueError('Invalid array')
  for x in v:validate(x,d['items'])
 elif t in ('number','integer'):
  if type(v) not in (int,float) or t=='integer' and type(v)!=int or not math.isfinite(v) or not d.get('minimum',-1e10)<=v<=d.get('maximum',1e10):raise ValueError('Out of range')
 elif t=='string' and type(v)!=str or t=='boolean' and type(v)!=bool:raise ValueError('Invalid type')
 if 'enum' in d and v not in d['enum']:raise ValueError('Unknown option')
def call(p):
 a=p.get('arguments',{});name=p['name'];validate(a,schemas[name])
 pipe=r'\\.\pipe\PlanetaryStudio1961'+os.getenv('PS_PIPE_TEST','')
 if not ctypes.windll.kernel32.WaitNamedPipeW(pipe,3000):raise ValueError('MCP OFF or Planetary Studio unavailable')
 with open(pipe,'r+b',buffering=0) as f:
  f.write((json.dumps(dict(op=name[12:],args=a))+'\n').encode())
  import io
  r=json.loads(io.BufferedReader(f).readline(48000000).decode('utf-8-sig'))
 if 'error'in r:raise ValueError(r['error'])
 im=r.pop('png',None)
 c=[dict(type='text',text=json.dumps(r))]
 if im:
  if a.get('share')!='send_png_to_client':raise ValueError('Explicit permission required')
  c.append(dict(type='image',mimeType='image/png',data=im))
 return dict(isError=False,content=c)
for line in sys.stdin.buffer:
 try:
  req=json.loads(line)
  if 'id' not in req:continue
  m=req['method'];p=req.get('params',{})
  if m=='initialize':res=dict(protocolVersion=p.get('protocolVersion','2025-06-18'),capabilities={'tools':{}},serverInfo=dict(name='planetary-studio-mcp',version='1.0.0'))
  elif m=='ping':res={}
  elif m=='tools/list':res={'tools':tools}
  elif m=='tools/call':res=call(p)
  else:raise ValueError('Unknown method')
  out=dict(jsonrpc='2.0',id=req['id'],result=res)
 except Exception as e:out=dict(jsonrpc='2.0',id=req.get('id') if isinstance(req,dict) else None,result=dict(isError=True,content=[dict(type='text',text=str(e))]))
 print(json.dumps(out),flush=True)
