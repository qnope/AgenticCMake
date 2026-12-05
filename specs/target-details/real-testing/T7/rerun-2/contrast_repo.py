# Same measure as contrast.py on the views of this repository's gui/CMakeLists.txt (comment line 1, highlighted line 2, ${VAR} line 42).
import sys; sys.argv=['x']
exec(open('contrast.py').read().split("lines=")[0])
lines={'line1 comment':(5,18),'line2 highlighted':(19,32),'line42 ${VAR}':(579,592)}
for f in ['repo_view_light.png','repo_view_dark.png','repo_view_hc.png']:
    im=Image.open(f).convert('RGB'); print('==',f)
    for name,(y0,y1) in lines.items():
        p=[im.getpixel((x,y)) for x in range(26,860) for y in range(y0,y1)]; bg=Counter(p).most_common(1)[0][0]
        cl={}
        for c in set(p):
            if cr(c,bg)<1.3: continue
            k=hue_key(c)
            if k not in cl or cr(c,bg)>cr(cl[k],bg): cl[k]=c
        print('  %-20s bg=%s'%(name,bg),' '.join('%s:#%02x%02x%02x=%.2f'%(k,*v,cr(v,bg)) for k,v in cl.items()))
