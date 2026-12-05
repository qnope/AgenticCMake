# Measures, on the screenshots of the CMakeLists view, the contrast of each text color
# (darkest/lightest pixel of each hue cluster) against the line background.
import colorsys
from PIL import Image
from collections import Counter
def lum(c):
    def ch(v):
        v/=255; return v/12.92 if v<=0.03928 else ((v+0.055)/1.055)**2.4
    return 0.2126*ch(c[0])+0.7152*ch(c[1])+0.0722*ch(c[2])
def cr(a,b):
    la,lb=sorted([lum(a),lum(b)],reverse=True); return (la+0.05)/(lb+0.05)
def hue_key(c):
    h,s,v=colorsys.rgb_to_hsv(*[x/255 for x in c])
    return 'grey' if s<0.25 else int(((h*360+15)%360)//30)
lines={'line1 cmake_minimum_required':(5,18),'line3 option "string"':(61,74),'line7 highlighted ${VAR}':(89,102),'line9 "demo"':(117,130),'line13 endif':(173,186)}
for f in ['view_light.png','view_dark.png','view_hc.png']:
    im=Image.open(f).convert('RGB')
    def px(y0,y1,x0,x1): return [im.getpixel((x,y)) for x in range(x0,x1) for y in range(y0,y1)]
    print('==',f)
    for name,(y0,y1) in lines.items():
        p=px(y0,y1,26,860); bg=Counter(p).most_common(1)[0][0]
        clusters={}
        for c in set(p):
            if cr(c,bg)<1.3: continue
            k=hue_key(c)
            if k not in clusters or cr(c,bg)>cr(clusters[k],bg): clusters[k]=c
        print('  %-30s bg=%s'%(name,bg), ' '.join('%s:%s=%.2f'%(k,'#%02x%02x%02x'%v,cr(v,bg)) for k,v in clusters.items() if Counter(p)[v]>=1))
    for name,(y0,y1) in [('gutter line1',(5,18)),('gutter line7',(89,102))]:
        p=px(y0,y1,0,22); bg=Counter(p).most_common(1)[0][0]
        m=max(set(p),key=lambda c:cr(c,bg)); print('  %-30s bg=%s number=#%02x%02x%02x %.2f'%(name,bg,*m,cr(m,bg)))
