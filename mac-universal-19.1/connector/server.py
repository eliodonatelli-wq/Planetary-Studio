import json,sys,os,socket,time
prefix="planetary09_"
tools=[]
ops={}
def tool(name,desc,op,key=None,domain=None):
    name=prefix+name
    schema={"type":"object","properties":{},"additionalProperties":False}
    if key:
        d=({"type":"integer","minimum":domain[0],"maximum":domain[1]} if isinstance(domain,tuple) else {"type":"string","enum":domain})
        schema.update(properties={key:d},required=[key])
    tools.append(dict(name=name,description=desc,inputSchema=schema))
    ops[name]=(op,key,domain)
tool("ping","Ping Planetary Studio 19.6.1 on this Mac.","P")
tool("status","Current controls, progress and last receipt. Waits locally up to 7 seconds for analysis/stack/Auto Pick. Poll while loading/analyzing/stacking or Auto Pick. Last calculation is historical; DONE confirms that calculation only.","T")
tool("import","picker asks user on Mac for SER/video/image, replacing session on approval. jupiter and moon are reserved for local test inputs and unavailable in source builds.","IVM","source",["picker","jupiter","moon"])
tool("bayer","Override Bayer on supported SER/mono AVI. Clears stack, reanalyzes. Auto follows header or mono AVI.","b","pattern",["auto","mono","RGGB","GRBG","GBRG","BGGR"])
tool("target","Clears stack, reranks. Lunar Surface only supports Manual Global Native.","t","target",["planet","lunar_surface"])
tool("seek","Preview by one-based original frame number.","F","frame",(1,2147483647))
tool("preview","Previous, next or return to calculated stack.","LNH","view",["previous","next","stack"])
tool("quality","Rank zero gives curve deciles. Positive one-based rank returns frame and relative score.","q","rank",(0,2147483647))
tool("pick_rank","Preview one-based quality rank, best first.","Q","rank",(1,2147483647))
tool("mode","Manual retains edits. ONLY on explicit request: auto_a/b force Global 2x and AI Planet60/Lunar40, may apply immediately to matching stack.","m","mode",["manual","auto_a","auto_b"])
tool("alignment","Manual Planet. Local forces Native.","a","alignment",["global","local"])
tool("scale","Manual Global Planet. Drizzle input <=2.5MP.","s","scale",["native","1.5x","2x"])
tool("pixfrac","Drizzle drop size in integer percent.","p","percent",(25,100))
tool("percent","Select best percentage of valid frames, without calculating.","S","percent",(1,100))
tool("count","Select exact number of best valid frames.","K","count",(1,2147483647))
tool("auto_pick","Estimate count only, Planet >=32 valid. Poll status. Does not enable Auto A/B.","A")
tool("calculate","Use raw_only for raw stack (requires Manual, neutral). configured only with explicit permission for current edits or Auto A/B. Poll status for new DONE.","C","intent",["raw_only","configured"])
tool("cancel","Cancel active stack or Auto Pick only.","c")
tool("save_stack","Save raw stack only. User must choose a new destination on Mac. Poll status for SAVED. JPEG 8 bit, others 16.","W","format",["tiff","fits","png","jpg"])
tool("set_rotation","Absolute clockwise angle on displayed stack or image. previous restores last MCP change.","RZU","angle",["90","0","previous"])
tool("sharpening","Final Finish Sharpening of displayed stack or image. get, previous or set with integer amount 0..100.","","action",["get","previous","set"])
tools[-1]['inputSchema']['properties']['amount']={"type":"integer","minimum":0,"maximum":100}
tool("rejections","Pre-ranking decode and stripe rejection totals.","J")
tool("rejection_frame","Pre-ranking reason for original one-based frame.","j","frame",(1,2147483647))
def encode(name,args):
    op,key,d=ops[name]
    if not isinstance(args,dict):raise ValueError
    if name==prefix+'sharpening' and args.get('action')=='set':
        if set(args)!={'action','amount'} or type(args['amount'])!=int or not 0<=args['amount']<=100:raise ValueError
        return bytes([128+args['amount']])
    if set(args)!=({key} if key else set()):raise ValueError
    if not key:return op.encode()
    v=args[key]
    if isinstance(d,list):
        i=d.index(v)
        if not op:return [b'G',b'B'][i]
        if len(op)>1:return op[i].encode()
    else:
        if type(v)!=int or not d[0]<=v<=d[1]:raise ValueError
        i=v
    return op.encode()+i.to_bytes(4,'big')
import base64,hashlib
with open(os.path.join(os.path.dirname(__file__),'details.json')) as f:rules=json.load(f)
desc={
'deconvolution':'Wiener radius_px (step 0.1), mix %. Or AI subject with independent Planet and Lunar slider percentages (not effective gain). Choose matching method explicitly.',
'bands':'Gaussian 3 bands or Classic. In Classic coarse means Local Contrast. Sharp only available in Gaussian.',
'clahe':'CLAHE intensity %, balance -100 Luma to +100 Chroma, local_scale %, contrast_limit multiplier.',
'mask':'Define and apply ellipse atomically. Full raw source pixels before crop, flips and rotation. x,y center from top left, rx,ry semiaxes, angle degrees, feather and limb %. All four geometry fields required for new ellipse. Reset group mask to clear.',
'denoise':'Select mode explicitly; strong/detail are AI profiles, amounts in percent. Setting a remembered value alone does not switch mode.',
'final':'Final Sharpening amount and masking, percent.',
'orton':'Orton Effect intensity % and radius in pixels.'
}
new={}
def register(action,description,props,required=(),patch=False):
    name=prefix+action
    if action not in ('db_status','details','color','folders','files','open_path'):
        props=dict(image_id={'type':'string'},revision={'type':'integer','minimum':0},**props)
        required=['image_id','revision',*required]
        description+=' Use latest image_id and revision from details or last response.'
    schema=dict(type='object',properties=props,required=list(required),additionalProperties=False)
    if patch:schema['minProperties']=3
    tools.append(dict(name=name,description=description,inputSchema=schema))
    new[name]=schema
register('details','Read actual displayed stack or image Details parameters, availability, image_id and revision. No pixels.',{})
for g,fields in rules.items():
    props={}
    for k,d in fields.items():
        if isinstance(d[0],str):props[k]=dict(type='string',enum=d)
        else:
            lo,hi,step,default=d
            props[k]=dict(type='integer' if step==1 else 'number',minimum=lo,maximum=hi)
            if step:props[k]['multipleOf']=step
    register(g,desc.get(g,g.title()+' band gain/noise %, radius multiplier, signed center, Sharp 0.01..1 Gaussian only.')+' Change only supplied fields.',props,patch=True)
register('clear_mask','Clear applied detail ellipse only, keeping feather and limb values.',{})
register('reset','Reset a single Details group. bands resets algorithm only. mask clears ellipse and resets protection. all_details only if explicitly requested.',{'group':dict(type='string',enum=list(rules)+['all_details'])},['group'])
register('restore','Restore the previous Details patch once, same image and revision only.',{})
register('image','ONLY on explicit user request to share a PNG with the MCP client. raw = unedited full input stack, current = exact viewer RGB16 buffer. Up to 4 MP. Never call automatically.',dict(view=dict(type='string',enum=['raw','current']),share=dict(type='string',enum=['send_png_to_client'])),['view','share'])
with open(os.path.join(os.path.dirname(__file__),'colors.json')) as f:colors=json.load(f)
for action,(desc,required,fields) in colors.items():
    props={}
    for k,d in fields.items():
        if isinstance(d,list):
            props[k]=dict(type='integer' if d[2]==1 else 'number',minimum=d[0],maximum=d[1])
            if d[2]:props[k]['multipleOf']=d[2]
        elif d=='boolean':props[k]=dict(type='boolean')
        elif d in ('curve','stroke'):
            props[k]=dict(type='array',minItems=2 if d=='curve' else 1,maxItems=16 if d=='curve' else 32,items=dict(type='array',minItems=2,maxItems=2,items=dict(type='number',minimum=0,maximum=1)))
        else:props[k]=dict(type='string',enum=d.split())
    register(action,desc,props,required,patch=bool(props and not required))
register('rgb_align','On current stack, relative to fixed green, X right Y down before rotation. Auto estimates from raw; manual requires all four absolute offsets in stack px, ±12, precision 0.01. No offsets for status, auto, reset.',dict(action=dict(type="string",enum=["status","auto","manual","reset"]),**{k:dict(type="number",minimum=-12,maximum=12) for k in ("red_x","red_y","blue_x","blue_y")}),["action"])
string=dict(type='string')
register('folders','Show session grants. Only the user can authorize input and output on the Mac via MCP Folders.',{})
register('files','List one authorized input directory. Relative path, empty for root. Optional case insensitive filename substring and extension without dot. Use next as offset.',dict(path=string,name=string,extension=string,offset=dict(type='integer',minimum=0)))
register('open_path','Import relative input path. Poll status for OPENED request. Only with explicit user consent: replace_unedited, after_finished (pass latest finished export receipt, image_id and revision), or discard_current (pass current image_id and revision, loses unsaved edits). For one approved ordered batch supply remaining relative paths in next_paths on the FIRST open, then after_finished with each new receipt in order without asking again. Never infer discard from batch consent. No project is saved.',
         dict(path=string,replace=dict(type='string',enum=['replace_unedited','after_finished','discard_current']),
              image_id=string,revision=dict(type='integer',minimum=0),receipt=string,next_paths=dict(type='array',items=string)),['path'])
register('export_path','Save to a NEW relative output path with .png, .tiff or .jpg. finished includes all current adjustments. raw_stack saves a video stack without edits. No overwrite.',dict(path=string,kind=dict(type='string',enum=['finished','raw_stack'])),['path','kind'])
endpoint=os.path.expanduser("~/Library/Caches/PlanetaryMCP1961/control.sock")
register("rotation","Read status or set absolute clockwise degrees (-180 to 180, positive clockwise, native rounding to 0.01°). Supply angle_degrees only for set. Reset to zero or restore previous MCP angle. Orient BEFORE Dodge & Burn. Changed geometry suspends strokes until restored.",dict(action=dict(type="string",enum=["status","set","reset","previous"]),angle_degrees=dict(type="number",minimum=-180,maximum=180)),["action"])
register("db_status","Final Touch Dodge & Burn controls, canvas geometry and revision. No pixels.",{})
params={"tool":dict(type="string",enum=["dodge","burn","erase"]),
        "mode":dict(type="string",enum=["free","mask","balanced"])}
for key,lo,hi in [("radius_px",1,750),("opacity",.1,12),("erase_opacity",1,100),("softness",0,100),
                  ("min_luma",0,100),("max_luma",0,100),("blur_px",0,60),("chroma",0,100),("mix",0,100)]:
    params[key]=dict(type="integer" if key=="blur_px" else "number",minimum=lo,maximum=hi)
register("db_set","Set brush controls for future strokes. Percent except image pixels. Mix and Oklab Burn compensation (chroma) apply to all strokes.",params,patch=True)
path_schema=dict(type="array",minItems=1,maxItems=128,items=dict(type="array",minItems=2,maxItems=2,items=dict(type="number",minimum=0,maximum=1)))
for op,what in [("db_stroke","Use selected tool"),("db_erase","Select eraser and attenuate both contributions")]:
    register(op,what+". One dab or continuous path of [x,y] in current rotated/cropped result, top-left 0,0 to bottom-right 1,1.",dict(points=path_schema),["points"])
register("db_undo","Undo last stroke including eraser.",{})
register("db_reset","Reset Mix to 60 retaining strokes or explicitly clear all Dodge & Burn.",dict(scope=dict(type="string",enum=["mix","all"])),["scope"])
register("db_preview","Only with explicit consent to share RGB16 PNG up to 4 MP. Before = finished before Dodge & Burn.",dict(view=dict(type="string",enum=["before","mask","result"]),share=dict(type="string",enum=["send_png_to_client"])),["view","share"])
def details(name,args):
    schema=new[name]
    if not isinstance(args,dict) or not set(schema['required'])<=args.keys()<=schema['properties'].keys() or len(args)<schema.get('minProperties',0):
        raise ValueError('Invalid or missing arguments')
    action=name[len(prefix):]
    q=dict(op=action,**args)
    if action in rules:
        q['set']={k:q.pop(k) for k in rules[action] if k in q}
    payload=json.dumps(q,allow_nan=False).encode()
    if len(payload)>8192:raise ValueError('Request too large')
    with socket.socket(socket.AF_UNIX) as c:
        c.settimeout(60)
        c.connect(endpoint)
        c.sendall(b'D'+len(payload).to_bytes(4,'big')+payload)
        with c.makefile('rb') as f:
            line=f.readline(1048576).decode().strip()
            if not line.startswith('{'):raise ValueError(line or 'No receipt')
            receipt=json.loads(line)
            parts=[dict(type='text',text=line)]
            if action in ('image','color_map','db_preview'):
                data=f.read(26000000)
                if not data.startswith(b'\x89PNG') or hashlib.sha256(data).hexdigest()!=receipt['sha256']:raise ValueError('Incomplete preview')
                parts.append(dict(type='image',mimeType='image/png',data=base64.b64encode(data).decode()))
            return dict(content=parts,isError=False)
for line in sys.stdin:
    try: msg=json.loads(line)
    except ValueError: continue
    if "id" not in msg: continue
    m=msg.get("method")
    p=msg.get("params") or {}
    out={"jsonrpc":"2.0","id":msg["id"]}
    if m=="initialize":
        ver=p.get("protocolVersion")
        out["result"]={"protocolVersion":ver if ver in ("2024-11-05","2025-03-26","2025-06-18","2025-11-25") else "2025-11-25","capabilities":{"tools":{}},"serverInfo":{"name":"planetary-mcp09","version":"0.1.0"}}
    elif m=="ping": out["result"]={}
    elif m=="tools/list": out["result"]={"tools":tools}
    elif m=="tools/call" :
        name=p.get("name")
        args=p.get("arguments",{})
        if isinstance(name,str) and name in new:
            try: out['result']=details(name,args)
            except (OSError,ValueError,TypeError,KeyError) as e:
                text='MCP OFF or Planetary Studio 19.6.1 closed' if isinstance(e,(FileNotFoundError,ConnectionRefusedError)) else str(e)
                out['result']=dict(isError=True,content=[dict(type='text',text=text)])
            print(json.dumps(out),flush=True);continue
        try: op=encode(name,args)
        except (KeyError,TypeError,IndexError,ValueError):
            out["error"]={"code":-32602,"message":"Invalid tool or arguments"}
            print(json.dumps(out),flush=True);continue
        try:
            deadline=time.monotonic()+7
            while True:
              with socket.socket(socket.AF_UNIX) as client:
                client.settimeout(15)
                client.connect(endpoint)
                client.sendall(op)
                text=client.makefile("rb").read(16384).decode() or "No receipt"
              if op!=b"T" or not text.startswith(("OK ANALYZING","OK LOADING","OK AUTO_PICK","OK STACKING")) or time.monotonic()>=deadline:break
              time.sleep(.45)
        except (FileNotFoundError,ConnectionRefusedError): text="MCP OFF or Planetary Studio 19.6.1 closed"
        except OSError: text="Local connection unavailable or timed out. Check permissions and Planetary Studio 19.6.1."
        out["result"]={"isError":not text.startswith(("OPEN ","PONG ","ROTATE ","SHARP ","OK ")),"content":[{"type":"text","text":text}]}
    else: out["error"]={"code":-32601,"message":"Unknown request"}
    print(json.dumps(out),flush=True)
