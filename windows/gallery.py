"""Convert build 9 factory recipes into resources for the WPF application."""
import plistlib, struct, pathlib
root=pathlib.Path('release_rc_build9')
rows=plistlib.loads((root/'Processing Presets.plist').read_bytes())
assert len(rows)==10
def floats(xs):
    return 'new float[]{'+','.join(str(float(x))+'f' for x in xs)+'}'
with open('windows/Factory.cs','w',encoding='utf-8-sig') as file:
    print('// Generated from Processing Presets.plist by windows/gallery.py\npartial class Studio {',file=file)
    print('    static string[] titles={'+','.join('"'+r['name']+'"' for r in rows)+'};',file=file)
    print('    static State[] factory={',file=file)
    for row in rows:
        s=row['state']; v=s['sliders']
        assert s['gaussianBands'] and s['bandRadius']==[100]*3 and s['bandCenter']==[0]*3
        assert len(s['selections'])<=1 and not any(v[k] for k in ['fineNoise','mediumNoise','coarseNoise','limb','finalAmount'])
        sel=(s['selections'] or [{}])[0]
        palette=struct.unpack('<15f',s['custom']['palette']) if s['reference']==4 else [0]*15
        lut=['Jupiter.cube','Jupiter.cube','Saturn.txt','Mars.txt','Embedded'][s['reference']]
        vals=[int(v.get(k,0)) for k in ['fine','medium','contrast','ai','radius','denoiseAI','denoiseNLM','temp','tint','sat','vib','referenceAmount']]
        if not s['reference']: vals[-1]=0
        extras=[v['black']]+sum(s.get('mixer',[[0]*3]*7),[])+[sel.get(k,0) for k in ['temp','sat','tint','luma','lo','hi','feather','range']]+list(palette)
        print('        new State{lut="'+lut+'",values=new int[]{'+','.join(map(str,vals))+'},',file=file)
        print('            extra='+floats(extras)+',',file=file)
        print('            curves=new float[][]{'+','.join(floats(sum(c,[])) for c in s['curves'])+'}},',file=file)
    print('    };\n}',file=file)
