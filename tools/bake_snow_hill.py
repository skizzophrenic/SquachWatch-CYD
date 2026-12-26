# bake_snow_hill.py -- makes the pixel art in include/snow_hill.h (pines, moon,
# lodge, igloo, props) and
# writes it as run-length tables: one byte a run, colour << 5 | length, a zero
# byte at the end of each row. Colour 0 is "leave what is there".
import sys, math, random
from PIL import Image
def grid(w,h): return [[0]*w for _ in range(h)]

# ---- pines: 1 deep 2 dark 3 mid 4 snow in shade 5 snow lit 6 snow from load 1 7 snow from load 2
def pine(w,h,tiers,seed):
    rnd=random.Random(seed); g=grid(w,h); cx=(w-1)/2.0
    trunk=max(3,h//11)
    tw=1 if w<16 else (2 if w<30 else 4)
    for y in range(h-trunk-2,h):
        for k in range(tw):
            x=int(cx+0.5)-tw//2+k
            g[y][x]=1 if k>=tw/2 or tw==1 else 2
    top=1 if h>20 else 0; bot=h-trunk
    # tier bottoms, wider apart lower down
    span=bot-top
    bots=[top+span*((i+1)/tiers)**0.86 for i in range(tiers)]
    jag=3 if w>=30 else 2
    order=range(tiers-1,-1,-1)                      # the lowest first: each one hangs over the next
    for i in order:
        yb=bots[i]; yt=(bots[i-2] if i>1 else top)-0 if i else top
        yt=yt+ (0 if i==0 else (bots[i-1]-yt)*0.35)
        hw=(w/2.0-0.6)*((i+1.0)/tiers)**0.92
        off=rnd.randrange(8)
        per=5 if w>=30 else 4
        edge={}
        for x in range(w):
            d=(x-cx)
            u=abs(d)/hw if hw>0 else 9
            if u>1.02: continue
            # boughs droop to a tip every few pixels, and the skirt lifts toward its ends
            tip=abs(((x+off)%per)-per//2)
            low=yb-1-tip*(1 if jag==2 else 1.0)-(u**2)*(1.6 if w>=30 else 0.8)
            # upper surface: the cone line
            up=yt+(yb-yt)*max(0.0,(u-0.06))*0.94
            if low<up: low=up if u<0.98 else up-1
            edge[x]=(up,low)
        for x,(up,low) in edge.items():
            d=x-cx
            for y in range(int(math.ceil(up)),int(low)+1):
                if not 0<=y<h: continue
                v=(y-up)/max(1.0,(low-up))
                side=d/max(1.0,hw)
                c=2
                if side>0.30: c=1
                elif side<-0.12 and v>0.35: c=3
                if v<0.22 and i>0 and abs(side)<0.75 : c=1        # under the skirt above
                if side<-0.55: c=3
                g[y][x]=c
            # snow lying along the outer slope and on the bough ends
            yy=int(math.ceil(up)); u=abs(d)/hw
            lit=5 if d<0.2*hw else 4
            depth=max(1,int(round((2.4 if w>=30 else 1.3)*(0.55+0.6*u))))
            clump=((x*7+off*3+i*5)%11)
            for k in range(depth+2):
                y=yy+k
                if not(0<=y<h) or y>int(low): break
                if k<depth and u>0.25:
                    if clump>8: g[y][x]=6
                    else: g[y][x]=lit
                elif u>0.20 and clump<7: g[y][x]=7 if k>depth else 6
            # tips: a fleck on every bough end
            tip=abs(((x+off)%per)-per//2)
            y=int(low)-1
            if 0<=y<h and g[y][x] in(1,2,3) and tip<=(1 if per>4 else 0) and w>=16:
                g[y][x]=6 if (x+i)%2 else 7
                if tip==0: g[y][x]=5 if d<0.15*hw else 4
    x=int(cx+0.5)
    g[0][x]=5
    if h>20: g[1][x]=3; g[1][x-1]=5
    return g

# ---- the moon: 1 rim shade 2 mare 3 mid 4 light 5 bright
def moon(r):
    n=2*r+1; g=grid(n,n)
    blobs=[(-5,-5,5.2),(0,-8,3.4),(5,1,4.4),(1,6,3.0),(-8,3,2.6),(7,-4,2.2)]
    crat=[(6,-9,1.3),(-9,-3,1.2),(-3,9,1.7),(9,6,1.4),(3,-2,1.0)]
    for y in range(n):
        for x in range(n):
            dx=x-r; dy=y-r; d=math.hypot(dx,dy)
            if d>r+0.25: continue
            l=(-dx*0.62-dy*0.50)/r                     # light from the upper left
            v=4.35+l*1.5-max(0,(d/r-0.72))*2.0
            for bx,by,br in blobs:
                q=math.hypot(dx-bx*r/15,dy-by*r/15)/(br*r/15)
                if q<1: v-=1.25*(1-q*q*0.6)
            for bx,by,br in crat:
                q=math.hypot(dx-bx*r/15,dy-by*r/15)/(br*r/15+0.4)
                if q<1: v+=0.9
                elif q<1.9 and (dx-bx*r/15)+(dy-by*r/15)>0: v-=0.7
            bay=[[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]][y&3][x&3]/16.0-0.5
            c=int(round(v+bay*0.75))
            g[y][x]=max(1,min(5,c))
    return g

def art(rows,key):
    w=max(len(r) for r in rows)
    return [[key.get(ch,0) for ch in r.ljust(w,'.')] for r in rows]

# ---- the lodge: 1 dark 2 log 3 lit log 4 snow in shade 5 snow lit 6 warm sill 7 stone
LODGE=art([
"..............................ss........",
".............................SSSs.......",
".............................kkkK.......",
"..................SS.........kKkK.......",
"................SSSSss.......kkkK.......",
"..............SSSSSSssss.....kKkK.......",
"............SSSSSSllssssss...kkkK.......",
"..........SSSSSSllllllssssss.kKkK.......",
"........SSSSSSllllllllllssssssssK.......",
"......SSSSSSllllllllllllllssssssss......",
"....SSSSSSdllllllllllllllLLdsssssss.....",
"...SSSSSdlffffflllllfffffLLLLdssssss....",
"..SSSS.ddlf...flllllf...fLLLLLddssss....",
"..SS...ddlf...flllllf...fLLLLLdd..ss....",
".......ddlf...flllllf...fLLLLLdd........",
".SSSSSSSSSfffffSSSSSfffffSSSSSSSSssssss.",
"SSSSSSSSSSSSSSSSSSSSSSSSSSSSSSssssssssss",
"SSSSSSSSSSSSSSSSSSSSSSSSSssssssssssssssss",
".dddddddddddddddddddddddddddddddddddddd.",
"..llllllllllllllllllllllllLLLLLLLLLLLL..",
"..lffffflllfffffllllfffffLLLLddddddLLL..",
"..df...fdddf...fddddf...fddddd6666dddd..",
"..lf...flllf...fllllf...fLLLLd6666dLLL..",
"..lf...flllf...fllllf...fLLLLd6666dLLL..",
"..dfffffdddfffffddddfffffddddd6666dddd..",
"..l66666lll66666llll66666LLLLd6666dLLL..",
"..llllllllllllllllllllllllLLLd6666dLLL..",
"..ddddddddddddddddddddddddddddddddddddd.",
],{'S':5,'s':4,'l':3,'L':2,'d':1,'f':1,'k':7,'K':1,'6':6})
for r in LODGE: del r[40:]

# ---- the igloo, 27 wide, its door a little left of the middle: 1 dark 2 seam 3 shade 4 mid 5 lit
def igloo():
    R=13;H=14; g=grid(27,H)
    for y in range(H):
        d=H-1-y+0.5; hw=R*math.sqrt(max(0,1-(d/H)**2))
        for x in range(27):
            dx=x-13
            if abs(dx)<=hw+0.2:
                l=-dx/13.0*0.9+d/H*0.9
                c=5 if l>0.42 else (4 if l>-0.15 else 3)
                g[y][x]=c
    for row,y in enumerate((3,7,11)):
        d=H-1-y+0.5; hw=R*math.sqrt(max(0,1-(d/H)**2))
        for x in range(27):
            if abs(x-13)<=hw-0.5: g[y][x]=2
        for x in range(2+(row&1)*3,27,6):
            for yy in range(y+1,min(H,y+4)):
                if yy<H and g[yy][x]>2 and abs(x-13)<hw+0.5: g[yy][x]=2
    # the tunnel: an arch that stands proud of the dome
    for y in range(4,H):
        half=[2,4,5,5,6,6,6,6,6,6][y-4]
        for x in range(10-half,10+half+1):
            if 0<=x<27: g[y][x]=5 if x<10+half-1 else 3
    for y in range(6,H):
        half=[2,3,4,4,4,4,4,4][y-6]
        for x in range(10-half,10+half+1): g[y][x]=1
    return g

ROCK=art([
"......555......",
"....5555544....",
"...455544433...",
"..3334433322...",
".333333322221..",
".3332332222211.",
"33322222222111.",
"3222222211111.."],{str(i):i for i in range(1,8)})
STUMP=art([
".5555544.",
"555555444",
".3322221.",
".3232211.",
".3322211.",
".3232211.",
"332222111"],{str(i):i for i in range(1,8)})
RAMP=art([
"............55.",
"...........5554",
".........555544",
"........5555443",
".......55554433",
"......555544333",
".....5555444333",
"....55554443332",
"...555544433322",
"..5555444433322",
".55554444333222",
"555544443332222",
"554444433332222"],{str(i):i for i in range(1,8)})

def calm(g):                                             # a lone pixel between two of a kind joins them, unless it is lit snow
    for row in g:
        for x in range(1,len(row)-1):
            if row[x-1]==row[x+1]!=row[x] and row[x-1] and row[x] in (1,2,3,6,7): row[x]=row[x-1]
        for x in range(1,len(row)-2):                    # and a pair of odd ones becomes one colour
            if row[x] in (6,7) and row[x+1] in (6,7): row[x+1]=row[x]
    return g
ART=[('PINE_A',calm(pine(45,68,6,5))),('PINE_B',calm(pine(37,54,5,11))),('PINE_C',calm(pine(27,40,4,2))),
     ('PINE_D',pine(15,22,3,4)),('PINE_E',pine(9,14,3,1)),
     ('MOON',moon(15)),('LODGE',LODGE),('IGLOO',igloo()),('ROCK',ROCK),('STUMP',STUMP),('RAMP',RAMP)]

def rle(g):
    out=[]
    for row in g:
        n=len(row)
        while n and row[n-1]==0: n-=1
        i=0
        while i<n:
            j=i
            while j<n and row[j]==row[i] and j-i<31: j+=1
            out.append(row[i]<<5|(j-i)); i=j
        out.append(0)
    return out
def write(path):
    tot=0
    B=[[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]]
    s='// Ordered dither, four pixels to a word: HILL_DITHER[strength 0..16][row & 3].\nstatic const uint32_t HILL_DITHER[17][4] = {\n'
    for k in range(17):
        s+='    { '+', '.join('0x%08Xu'%sum(0xFF<<(8*x) for x in range(4) if k>B[y][x]) for y in range(4))+' },\n'
    s+='};\n'
    for name,g in ART:
        b=rle(g); tot+=len(b)
        s+='static const uint8_t HILL_%s[] = {   // %dx%d\n'%(name,len(g[0]),len(g))
        for i in range(0,len(b),24): s+='    '+','.join(str(v) for v in b[i:i+24])+',\n'
        s+='};\n'
    open(path,'wb').write(s.encode())
    print('art bytes',tot,[(n,len(rle(g))) for n,g in ART])
def preview(path,k=6):
    P={'PINE':[0,(0,36,85),(0,73,85),(36,109,85),(109,146,255),(219,255,255),(36,109,85),(36,109,85)],
       'MOON':[0,(109,109,170),(146,146,170),(182,182,255),(219,219,255),(255,255,255)],
       'LODG':[0,(36,0,0),(109,36,0),(146,73,0),(146,182,255),(219,255,255),(255,182,0),(109,109,85)],
       'IGLO':[0,(36,36,85),(109,146,170),(146,182,255),(182,219,255),(255,255,255)],
       'ROCK':[0,(36,36,85),(73,73,85),(109,109,85),(146,182,255),(219,255,255)],
       'STUM':[0,(36,0,0),(73,36,0),(146,73,0),(146,182,255),(219,255,255)],
       'RAMP':[0,(36,73,170),(73,109,170),(109,146,255),(182,219,255),(255,255,255)]}
    W=sum(len(g[0])+3 for _,g in ART); H=max(len(g) for _,g in ART)
    items=[]
    for name,g in ART:
        items.append((name,g,0))
        if name in('PINE_A','PINE_B','PINE_C'): items.append((name,g,1)); 
        if name=='PINE_A': items.append((name,g,2))
    W=sum(len(g[0])+3 for _,g,_ in items)
    im=Image.new('RGB',(W,H+2),(73,109,170)); x=1
    for name,g,ld in items:
        pal=list(P[name[:4]])
        if name[:4]=='PINE':
            if ld>=1: pal[6]=(182,219,255)
            if ld>=2: pal[7]=(219,255,255)
        for yy,row in enumerate(g):
            for xx,c in enumerate(row):
                if c: im.putpixel((x+xx,H-len(g)+yy+1),pal[c])
        x+=len(g[0])+3
    im.resize((W*k,(H+2)*k),Image.NEAREST).save(path); print(im.size)
if __name__=='__main__':
    # python tools/bake_snow_hill.py art.inc [preview.png]: paste art.inc over the
    # tables at the top of include/snow_hill.h, from HILL_DITHER to HILL_RAMP.
    write(sys.argv[1])
    if len(sys.argv)>2: preview(sys.argv[2],5)
