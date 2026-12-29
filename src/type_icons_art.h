// SquachWatch-CYD -- the detection-type icons (Theme::drawTypeIcon).
//
// Picked by the owner from the Icon Lab (2026-11-28): five new takes on every
// icon, each drawn with nothing but TFT_eSPI primitives and checked at s=8, 14
// and 24 through the CYD's 8-bit RGB332 frame. Included once, from theme.cpp,
// inside namespace Theme.
//
// `s` is a half-size: the art sits roughly 2s by 2s around (cx, cy). It is
// drawn opaquely and erases nothing, so the caller owns the background; a few
// icons cut holes in BG, which alert_skin.cpp lends to the title-bar colour.
//
// The rule from the first redesign still stands: nothing important in a value
// near BG (10,0,15) -- a black product is a mid tone with a lit edge.
#pragma once

static constexpr uint16_t ICO_RGB(int r, int g, int b) {
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
static constexpr uint16_t SHELL = 0x6B70, SHELL_HI = 0x9D38, SHELL_LO = 0x39EA, ICO_INK = 0x18C4,
    ICO_GLASS = 0x2350, ICO_LENS = 0x069B, ICO_METAL = 0x94B4, ICO_METAL2 = 0xD6BC,
    ICO_WARN = 0xF9E5, ICO_LED = 0xFEE7, ICO_APPLE = 0xE165, ICO_APPLE_HI = 0xFBEC,
    ICO_APPLE_LO = 0x90A3, ICO_STEM = 0x7AA5, ICO_LEAF = 0x3E0A, ICO_SHEEN = 0xFFFF,
    ICO_PLASTIC = 0xEF3A;

// A housing (lit top, dark underside) and a lens (socket, glass, catchlight).
[[maybe_unused]] static void housing(TFT_eSPI& t,int x,int y,int w,int h){
    t.fillRect(x,y,w,h,SHELL);
    t.fillRect(x,y,w,(h/6)?h/6:1,SHELL_HI);
    t.fillRect(x,y+h-((h/8)?h/8:1),w,(h/8)?h/8:1,SHELL_LO);
}
[[maybe_unused]] static void lens(TFT_eSPI& t,int cx,int cy,int r){
    t.fillCircle(cx,cy,r,ICO_INK);
    t.fillCircle(cx,cy,(r*2)/3,ICO_GLASS);
    t.fillCircle(cx-r/3,cy-r/3,(r/4)?r/4:1,ICO_SHEEN);
}

// ---- Cameras: shared helpers and colours -------------------------------------------
// Group a: the camera family -- FLOCK, ALPR, CAMERA, RING, AXON.
// Shared look: light from the top-left (lit top/left edges, dark
// bottom/right edges), every lens is the shared lens() with a metal bezel,
// and pass 5 of every type is the same bold "sticker" style (white outline,
// flat colours) so the owner can pick a matching set.

static inline int a_q(int v){ return v>0?v:1; }

// Tones picked to land cleanly on the 3-3-2 frame (no banding surprises).
static constexpr uint16_t
  A_BLK    = ICO_RGB(96,96,128),   // "black" plastic as a mid tone (109,109,170)
  A_BLK_HI = ICO_RGB(160,160,160), // its lit edge                  (182,182,170)
  A_BLK_LO = ICO_RGB(64,64,64),    // its shadow side               (73,73,85)
  A_BLK_DK = ICO_RGB(32,32,64),    // deepest accent                (36,36,85)
  A_SOL    = ICO_RGB(32,64,128),   // solar cells                   (36,73,170)
  A_SOL_HI = ICO_RGB(96,160,255),  // sky caught in the glass
  A_SOL_LN = ICO_RGB(0,32,64),     // cell lines
  A_IR     = ICO_RGB(255,32,0),    // IR / record red
  A_IR_LO  = ICO_RGB(128,0,0),
  A_RB     = ICO_RGB(0,192,255),   // Ring's blue light
  A_RB_HI  = ICO_RGB(160,255,255),
  A_RB_LO  = ICO_RGB(0,96,192),
  A_NI     = ICO_RGB(192,192,192), // satin nickel
  A_NI_LO  = ICO_RGB(128,128,128),
  A_YEL    = ICO_RGB(255,200,0),
  A_GRN    = ICO_RGB(0,224,64),
  A_WOOD   = ICO_RGB(160,96,32),
  A_WOOD_HI= ICO_RGB(224,160,64),
  A_WOOD_LO= ICO_RGB(96,64,0),
  A_BRICK  = ICO_RGB(160,64,32),
  A_MORTAR = ICO_RGB(96,64,64),
  A_NAVY   = ICO_RGB(64,64,160),
  A_NAVY_HI= ICO_RGB(96,96,192),
  A_NAVY_LO= ICO_RGB(32,32,128),
  A_ROAD   = ICO_RGB(96,96,96),
  A_POLRED = ICO_RGB(255,0,0),
  A_POLBLU = ICO_RGB(0,64,255),
  A_WHITE  = ICO_RGB(255,255,255);

// A lit box: shadow under and right, a highlight along the top and left.
static void a_box(TFT_eSPI& t,int x,int y,int w,int h,int r,uint16_t base,uint16_t hi,uint16_t lo){
    int m = (w<h?w:h);
    if (r*2 > m) r = m/2;
    int e = a_q(m/10);
    t.fillRoundRect(x,y,w,h,r,lo);
    t.fillRoundRect(x,y,w-e,h-e,r,base);
    for (int i=0;i<e;i++){
        t.drawFastHLine(x+r,y+i,w-e-2*r,hi);
        t.drawFastVLine(x+i,y+r,h-e-2*r,hi);
    }
}
// The family lens: a metal bezel lit from the top-left around the shared lens().
static void a_lens(TFT_eSPI& t,int cx,int cy,int r){
    if (r < 2) r = 2;
    int b = a_q(r/4);
    t.fillCircle(cx,cy,r+b,A_NI_LO);
    if (r >= 4) {
        t.fillCircle(cx-a_q(b/2),cy-a_q(b/2),r+b-a_q(b/2),A_NI);
        t.fillCircle(cx,cy,r,A_NI_LO);
    }
    lens(t,cx,cy,r);
    if (r >= 5) t.drawCircle(cx,cy,(r*2)/3,ICO_LENS);
    if (r >= 5) t.fillCircle(cx-r/3,cy-r/3,a_q(r/4),ICO_SHEEN);
}
// Eight points round a circle (x100), for LED rings.
static const int8_t A_RX[8]={100,71,0,-71,-100,-71,0,71};
static const int8_t A_RY[8]={0,71,100,71,0,-71,-100,-71};
static void a_irRing(TFT_eSPI& t,int cx,int cy,int R,int d){
    t.fillCircle(cx,cy,R+d+a_q(d/2),A_BLK_DK);
    for (int k=0;k<8;k++){
        int x=cx+R*A_RX[k]/100, y=cy+R*A_RY[k]/100;
        if (d<=1) t.drawPixel(x,y,A_IR); else { t.fillCircle(x,y,d,A_IR_LO); t.fillCircle(x,y,d-1,A_IR); }
    }
}
// A solar panel as a tilted parallelogram: front-bottom edge (bx0..bx1, by),
// back-top edge shifted right by k at ty.
static void a_panel(TFT_eSPI& t,int bx0,int bx1,int by,int ty,int k,int s){
    t.fillTriangle(bx0,by,bx1,by,bx1+k,ty,A_SOL);
    t.fillTriangle(bx0,by,bx1+k,ty,bx0+k,ty,A_SOL);
    int n = s>=14 ? 4 : 2;
    for (int i=1;i<n;i++){
        int xb=bx0+(bx1-bx0)*i/n;
        t.drawLine(xb,by,xb+k,ty,A_SOL_LN);
    }
    int my=(by+ty)/2;
    t.drawLine(bx0+k/2,my,bx1+k/2,my,A_SOL_LN);
    // sky glint in the upper-left cell
    if (s>=12) t.fillTriangle(bx0+k+1,ty+1,bx0+k+(bx1-bx0)/3,ty+1,bx0+k*2/3+1,ty+(by-ty)/3,A_SOL_HI);
    else t.drawPixel(bx0+k+1,ty+1,A_SOL_HI);
    t.drawLine(bx0+k,ty,bx1+k,ty,A_SOL_HI);                    // lit back edge
    int f=a_q(s/10);
    t.fillRect(bx0,by,bx1-bx0+1,f,ICO_METAL2);                // aluminium frame
    t.drawLine(bx1,by,bx1+k,ty,ICO_METAL);
}

// =====================================================================
// FLOCK
// =====================================================================










// =====================================================================
// ALPR
// =====================================================================










// =====================================================================
// CAMERA
// =====================================================================










// =====================================================================
// RING
// =====================================================================
// The classic Ring doorbell face, reused by several passes.
static void a_ringBell(TFT_eSPI& t,int cx,int cy,int w,int h,int s,bool nickel){
    int x=cx-w/2, y=cy-h/2, r=w/3;
    uint16_t plate = nickel ? A_NI : A_BLK, plHi = nickel ? A_WHITE : A_BLK_HI, plLo = nickel ? A_NI_LO : A_BLK_LO;
    a_box(t,x,y,w,h,r,plate,plHi,plLo);
    // black glass face on the top half
    int m=a_q(w/8);
    int gy=y+m, gh=h/2-m;
    t.fillRoundRect(x+m,gy,w-2*m-a_q(w/12),gh,(w-2*m)/3,nickel?A_BLK_LO:A_BLK_DK);
    t.drawFastHLine(x+m+(w-2*m)/3,gy,w-2*m-(w-2*m)*2/3,A_BLK_HI);
    a_lens(t,cx-a_q(w/24),gy+gh*2/5,w/4<2?2:w/4);
    if (s>=14) { t.fillCircle(cx-w/5,gy+gh*4/5,a_q(s/20),A_BLK_DK); t.fillCircle(cx+w/5-1,gy+gh*4/5,a_q(s/20),A_BLK_DK); }
    // the button with its blue light ring
    int bcy=y+h*3/4, br=w*3/10<2?2:w*3/10;
    int rt=a_q(br/3);
    t.fillCircle(cx,bcy,br+a_q(s/16),plLo);
    t.fillCircle(cx,bcy,br,A_RB);
    t.fillCircle(cx-a_q(br/4),bcy-a_q(br/4),a_q(br/3),A_RB_HI);
    t.fillCircle(cx,bcy,br-rt,nickel?A_NI:A_BLK);
    if (br-rt>=3) t.fillCircle(cx-1,bcy-1,(br-rt)/2,nickel?A_WHITE:A_BLK_HI);
}











// =====================================================================
// AXON
// =====================================================================
// A body camera front, reused by several passes.
static void a_bodyCam(TFT_eSPI& t,int cx,int cy,int w,int h,int s,bool rec){
    int x=cx-w/2, y=cy-h/2;
    a_box(t,x,y,w,h,w/5,A_BLK,A_BLK_HI,A_BLK_LO);
    // yellow accent band across the top
    t.fillRect(x+w/5,y+a_q(h/16),w-2*(w/5)-a_q(w/12),a_q(h/12),A_YEL);
    // lens, upper middle
    a_lens(t,cx-a_q(w/24),y+h*2/5,w*3/10<2?2:w*3/10);
    // record light top-right
    int rx=x+w-w/5, ry=y+h/5+a_q(h/16);
    if (rec) t.fillCircle(rx,ry,a_q(w/8)+1,A_IR_LO);
    t.fillCircle(rx,ry,a_q(w/10),A_IR);
    // speaker slots + event button low down
    if (s>=14) for(int i=0;i<3;i++) t.drawFastHLine(cx-w/4,y+h*3/4+i*2-2,w/2,A_BLK_DK);
    t.fillRect(cx-w/5,y+h-h/6,w*2/5,a_q(h/12),A_GRN);
}

// FLOCK: Icon Lab pass 1
static void icoFlock(TFT_eSPI& t, int cx, int cy, int s) {
    int pw = s/4<2?2:s/4;
    int px = cx-s*2/3-pw/2;
    int top = cy-s*3/5, bot = cy+s*11/10;
    t.fillRect(px,top,pw,bot-top,ICO_METAL);
    t.fillRect(px,top,a_q(pw/3),bot-top,ICO_METAL2);
    t.fillRect(px+pw-a_q(pw/3),top,a_q(pw/3),bot-top,SHELL_LO);
    // panel above
    a_panel(t,cx-s*6/5,cx+s/3,cy-s/2,cy-s*11/10,s/2,s);
    // camera: side of the box, then its face toward us on the right
    int bx=cx-s/2, by=cy-s/5, bw=s*3/2, bh=s*3/4;
    t.fillRect(px+pw,by+bh/3,a_q(s/6),bh/3,A_BLK_LO);        // clamp
    a_box(t,bx,by,bw,bh,s/6,A_BLK,A_BLK_HI,A_BLK_LO);
    t.fillRect(bx-s/8,by-a_q(s/8),bw+s/4,a_q(s/6),A_BLK_HI);  // sun hood
    t.fillRect(bx-s/8,by-a_q(s/8)+a_q(s/6),bw+s/4,a_q(s/12),A_BLK_DK);
    a_lens(t,cx+s*5/8,by+bh/2,s*3/10);
    if (s>=12) t.fillCircle(bx+s/4,by+bh/2,a_q(s/16),A_GRN);   // status
    // battery box on the pole, low down
    if (s>=12) a_box(t,px-s/6,cy+s*2/3,pw+s/3,s/3,1,A_BLK,A_BLK_HI,A_BLK_LO);
}

// AXON: Icon Lab pass 4
static void icoAxon(TFT_eSPI& t, int cx, int cy, int s) {
    int w=s*7/5, h=s*2;
    // red halo rings around the record light
    int rx=cx-w/2+w-w/5, ry=cy-h/2+h/5+a_q(h/16);
    for(int i=1;i<=2;i++) t.drawCircle(rx,ry,s/4+i*s/4,i==1?A_IR:A_IR_LO);
    a_bodyCam(t,cx,cy,w,h,s,true);
    if (s>=12) t.fillCircle(rx-a_q(s/20),ry-a_q(s/20),a_q(s/24),A_WHITE);
}

// ALPR: Icon Lab pass 1
static void icoAlpr(TFT_eSPI& t, int cx, int cy, int s) {
    // side face (left, in shadow)
    int fx0=cx-s/2, fx1=cx+s, fy0=cy-s*3/5, fy1=cy+s*3/5;
    int d=s/2;
    t.fillTriangle(fx0-d,fy0-d/2,fx0,fy0,fx0,fy1,A_BLK_LO);
    t.fillTriangle(fx0-d,fy0-d/2,fx0,fy1,fx0-d,fy1-d/2,A_BLK_LO);
    // top face (lit)
    t.fillTriangle(fx0-d,fy0-d/2,fx1-d,fy0-d/2,fx1,fy0,A_BLK_HI);
    t.fillTriangle(fx0-d,fy0-d/2,fx1,fy0,fx0,fy0,A_BLK_HI);
    // front face
    t.fillRect(fx0,fy0,fx1-fx0,fy1-fy0,A_BLK);
    t.drawFastVLine(fx0,fy0,fy1-fy0,A_BLK_HI);
    t.fillRect(fx0,fy1-a_q(s/10),fx1-fx0,a_q(s/10),A_BLK_DK);
    // hood lip overhanging the face
    t.fillRect(fx0-1,fy0,fx1-fx0+a_q(s/8),a_q(s/8),A_NI);
    // IR ring + lens
    int lx=(fx0+fx1)/2, ly=(fy0+fy1)/2+a_q(s/16);
    int R=s*2/5, dd=s>=20?2:(s>=12?1:1);
    a_irRing(t,lx,ly,R,s>=20?3:(s>=12?2:1));
    (void)dd;
    lens(t,lx,ly,s/4<2?2:s/4);
    // mount bracket underneath
    t.fillRect(lx-a_q(s/10),fy1,a_q(s/5),s/3,ICO_METAL);
    t.fillRect(lx-s/3,fy1+s/3,s*2/3,a_q(s/6),ICO_METAL2);
}

// CAMERA: Icon Lab pass 1
// The lower half of a ball, nothing painted above it: the icon also stands on
// pictures, where a cut in the background colour shows as a black box.
static void a_halfBall(TFT_eSPI& t, int cx, int cy, int r, uint16_t c) {
    int x=r;
    for(int y=0;y<=r;y++){ while(x*x+y*y>r*r+r) x--; t.drawFastHLine(cx-x,cy+y,2*x+1,c); }
}
static void icoCamera(TFT_eSPI& t, int cx, int cy, int s) {
    // ceiling line
    int cl=cy-s*4/5;
    t.fillRect(cx-s*13/10,cl,s*13/5,a_q(s/8),ICO_METAL);
    t.drawFastHLine(cx-s*13/10,cl,s*13/5,ICO_METAL2);
    // white base ring
    int by=cl+a_q(s/8), bh=s*2/5;
    t.fillRoundRect(cx-s*11/10,by,s*11/5,bh,a_q(s/8),ICO_PLASTIC);
    t.drawFastHLine(cx-s*11/10+1,by,s*11/5-2,A_WHITE);
    t.fillRect(cx-s*11/10,by+bh-a_q(s/10),s*11/5,a_q(s/10),ICO_METAL);
    // smoked bubble
    int dy=by+bh, R=s;
    a_halfBall(t,cx,dy,R,A_BLK_LO);
    a_halfBall(t,cx-a_q(s/16),dy,R-a_q(s/10),A_BLK);
    t.fillRoundRect(cx-s*11/10,by,s*11/5,bh,a_q(s/8),ICO_PLASTIC);   // re-cover the cut
    t.drawFastHLine(cx-s*11/10+1,by,s*11/5-2,A_WHITE);
    t.fillRect(cx-s*11/10,by+bh-a_q(s/10),s*11/5,a_q(s/10),ICO_METAL);
    // the lens inside, looking down and to the right
    a_lens(t,cx+s/5,dy+s*2/5,s/3);
    // curved glint on the bubble
    if (s>=12) {
        for(int i=0;i<a_q(s/12);i++) t.drawLine(cx-R*3/4+i,dy+s/8,cx-R/3+i,dy+R*3/4,A_BLK_HI);
    } else t.drawPixel(cx-R/2,dy+s/4,A_BLK_HI);
}

// RING: Icon Lab pass 1
static void icoRing(TFT_eSPI& t, int cx, int cy, int s) {
    a_ringBell(t,cx,cy,s*6/5,s*2+s/5,s,true);
}

// ---- Trackers and beacons: shared helpers and colours ------------------------------
// Icon lab group b: AIRTAG, SAMSUNG_TAG, GOOGLE_TAG, TILE, IBEACON.
// Colours are picked to land on RGB332 steps so they stay distinct.

// ---- palette (group b) --------------------------------------------------
static constexpr uint16_t B_WHITE  = ICO_RGB(255,255,255);  // pure gloss
static constexpr uint16_t B_FACE   = ICO_RGB(200,200,200);  // off-white plastic (pale blue-white)
static constexpr uint16_t B_LGREY  = ICO_RGB(170,170,170);  // light shade / light steel
static constexpr uint16_t B_STEEL  = ICO_RGB(140,140,140);  // stainless
static constexpr uint16_t B_DGREY  = ICO_RGB(100,100,100);  // dark shade
static constexpr uint16_t B_STEEL_LO = ICO_RGB(100,100,140); // stainless in shadow
static constexpr uint16_t B_CHAR   = ICO_RGB(72,72,72);     // charcoal (just above the BG floor)
static constexpr uint16_t B_GRAPH  = ICO_RGB(72,72,72);     // graphite plastic (Samsung black)
static constexpr uint16_t B_GRAPH_HI = ICO_RGB(140,140,140);
static constexpr uint16_t B_GRAPH_MID = ICO_RGB(100,100,100);
static constexpr uint16_t B_GRAPH_LO = ICO_RGB(40,40,64);
static constexpr uint16_t B_TAN    = ICO_RGB(200,110,40);   // leather
static constexpr uint16_t B_TAN_HI = ICO_RGB(240,160,80);
static constexpr uint16_t B_TAN_LO = ICO_RGB(140,64,0);
static constexpr uint16_t B_GBLUE  = ICO_RGB(66,133,244);
static constexpr uint16_t B_GRED   = ICO_RGB(234,67,53);
static constexpr uint16_t B_GYEL   = ICO_RGB(251,188,5);
static constexpr uint16_t B_GGRN   = ICO_RGB(52,168,83);
static constexpr uint16_t B_JADE   = ICO_RGB(80,170,130);
static constexpr uint16_t B_JADE_HI= ICO_RGB(150,230,190);
static constexpr uint16_t B_JADE_LO= ICO_RGB(40,110,80);
static constexpr uint16_t B_MINT   = ICO_RGB(120,230,190);
static constexpr uint16_t B_MINT_LO= ICO_RGB(60,160,120);
static constexpr uint16_t B_WAVE   = ICO_LENS;
static constexpr uint16_t B_WOOD   = ICO_RGB(180,120,60);
static constexpr uint16_t B_WOOD_HI= ICO_RGB(230,170,100);
static constexpr uint16_t B_WOOD_LO= ICO_RGB(120,70,30);

// ---- helpers ------------------------------------------------------------
static inline int b_m(int v){ return v > 0 ? v : 1; }
// sin*1000 for multiples of 15 degrees (screen angles: 0 = right, 90 = down)
static int b_sin(int d){
    const int T[7] = {0,259,500,707,866,966,1000};
    d = ((d % 360) + 360) % 360;
    if (d <= 90)  return  T[d/15];
    if (d <= 180) return  T[(180-d)/15];
    if (d <= 270) return -T[(d-180)/15];
    return -T[(360-d)/15];
}
static int b_cos(int d){ return b_sin(d + 90); }
// polyline arc, a0..a1 in multiples of 15
static void b_arc(TFT_eSPI& t,int cx,int cy,int r,int a0,int a1,uint16_t c){
    int px = cx + r*b_cos(a0)/1000, py = cy + r*b_sin(a0)/1000;
    for (int a = a0 + 15; a <= a1; a += 15) {
        int x = cx + r*b_cos(a)/1000, y = cy + r*b_sin(a)/1000;
        t.drawLine(px,py,x,y,c); px = x; py = y;
    }
}
static void b_arcw(TFT_eSPI& t,int cx,int cy,int r,int a0,int a1,int w,uint16_t c){
    for (int i = 0; i < w; i++) b_arc(t,cx,cy,r+i,a0,a1,c);
}
// filled pie slice a0..a1 (multiples of 15)
static void b_pie(TFT_eSPI& t,int cx,int cy,int r,int a0,int a1,uint16_t c){
    for (int a = a0; a < a1; a += 15)
        t.fillTriangle(cx,cy, cx + r*b_cos(a)/1000, cy + r*b_sin(a)/1000,
                       cx + r*b_cos(a+15)/1000, cy + r*b_sin(a+15)/1000, c);
}
// thick ring
static void b_ring(TFT_eSPI& t,int cx,int cy,int r,int w,uint16_t c){
    for (int i = 0; i < w; i++) t.drawCircle(cx,cy,r-i,c);
}
// AirTag face: steel rim peeking bottom-right, glossy white dome
static void b_airtag(TFT_eSPI& t,int cx,int cy,int R){
    int o = b_m(R/7);
    t.fillCircle(cx, cy, R, B_STEEL_LO);                    // stainless back, shadow side
    t.fillCircle(cx - b_m(o/2), cy - b_m(o/2), R - b_m(o/2), B_STEEL);
    b_arc(t, cx, cy, R - 1, 15, 75, B_FACE);                 // polished glint
    int F = R - o - (R >= 10 ? b_m(R/12) : 0);
    t.fillCircle(cx - o, cy - o, F, B_LGREY);                // white face, edge shade
    t.fillCircle(cx - o - b_m(o/2), cy - o - b_m(o/2), F - b_m(o/2), B_FACE);
    t.fillCircle(cx - o - F/5, cy - o - F/5, F*3/5, B_WHITE);
}

// ===================== AIRTAG =====================










// ===================== SAMSUNG_TAG =====================
// SmartTag2 body: tall rounded oblong with a big keyring cut-out at the top.
static void b_smarttag(TFT_eSPI& t,int cx,int cy,int s,uint16_t body,uint16_t hi,uint16_t lo,uint16_t wall){
    int w = s*5/4, h = s*2, x0 = cx - w/2, y0 = cy - s, r = s*9/20;
    int e = b_m(s/12);
    t.fillRoundRect(x0, y0, w, h, r, lo);
    t.fillRoundRect(x0, y0, w - e, h - e, r, hi);
    t.fillRoundRect(x0 + e, y0 + e, w - 2*e, h - 2*e - (e>1?e/2:0), r - e, body);
    // keyring hole
    int hw = s*7/10, hh = s*11/20, hx = cx - hw/2, hy = y0 + (s >= 12 ? s/5 : 2);
    t.fillRoundRect(hx, hy, hw, hh, b_m(hh/2 - 1), BG);
    t.fillRect(hx + b_m(hh/3), hy + hh - b_m(s/10), hw - 2*b_m(hh/3), b_m(s/10), wall);  // inner wall lit
}











// ===================== GOOGLE_TAG =====================








static void b_quad(TFT_eSPI& t,int x0,int y0,int x1,int y1,int x2,int y2,int x3,int y3,uint16_t c){
    t.fillTriangle(x0,y0,x1,y1,x2,y2,c); t.fillTriangle(x0,y0,x2,y2,x3,y3,c);
}


// ===================== TILE =====================
static constexpr uint16_t B_BRASS    = ICO_RGB(230,190,70);
static constexpr uint16_t B_BRASS_LO = ICO_RGB(160,110,20);
// Tile Mate: rounded square, round hole in the top-left corner, a flat
// round button pressed into the middle (outline only, so it never reads as a lens).
static void b_tile(TFT_eSPI& t,int cx,int cy,int s,uint16_t face,uint16_t hi,uint16_t lo,uint16_t btn){
    int w = s*8/5, x0 = cx - w/2, y0 = cy - w/2, r = s*3/10, e = b_m(s/12);
    t.fillRoundRect(x0, y0, w, w, r, lo);
    t.fillRoundRect(x0, y0, w - e, w - e, r, hi);
    t.fillRoundRect(x0 + e, y0 + e, w - 2*e, w - 2*e - (e>1?e/2:0), r - e, face);
    // corner hole with a lit far wall
    int ho = s >= 12 ? s*7/20 + e/2 : 4;
    int hx = x0 + ho, hy = y0 + ho, hr = s >= 12 ? s*9/40 : 2;
    if (s >= 12) {
        t.fillCircle(hx, hy, hr + 1, lo);
        t.fillCircle(hx, hy, hr, BG);
        b_arc(t, hx, hy, hr, 30, 150, lo);
    } else {                                     // a clean 5x5 octagon at icon size
        t.fillRect(hx - 2, hy - 1, 5, 3, BG);
        t.fillRect(hx - 1, hy - 2, 3, 5, BG);
    }
    // button
    int bx = cx + s/10, by = cy + s/10, br = s*2/5;
    if (s < 12) return;
    t.drawCircle(bx, by, br, btn);
    b_arc(t, bx, by, br + 1, 0, 90, hi); b_arc(t, bx, by, br - 1, 180, 270, btn);
}











// ===================== IBEACON =====================
static inline int b_wn(int s){ return s < 12 ? 2 : 3; }
static inline int b_wstep(int s){ return s < 12 ? s*2/5 : s/3; }
static void b_waves(TFT_eSPI& t,int x,int y,int r0,int step,int n,int a0,int a1,int w){
    for (int i = 0; i < n; i++) b_arcw(t, x, y, r0 + i*step, a0, a1, w, B_WAVE);
}

// AIRTAG: Icon Lab pass 3
static void icoAirtag(TFT_eSPI& t, int cx, int cy, int s) {
    int dy = s/4;
    // ring
    int rr = s*2/5, ry = cy - s*5/4;
    b_ring(t, cx, ry, rr, b_m(s/8), B_STEEL);
    b_arc(t, cx, ry, rr, 180, 270, B_WHITE);
    // strap
    t.fillRoundRect(cx - s/4, ry + rr - b_m(s/8), s/2, s, b_m(s/8), B_TAN_LO);
    t.fillRect(cx - s/4 + 1, ry + rr - b_m(s/8), b_m(s/8), s*3/4, B_TAN);
    // cup
    int L = s*19/20;
    t.fillCircle(cx + b_m(s/12), cy + dy + b_m(s/12), L, B_TAN_LO);
    t.fillCircle(cx, cy + dy, L, B_TAN);
    b_arc(t, cx, cy + dy, L - 1, 195, 255, B_TAN_HI);
    if (s >= 12) {   // stitching
        for (int a = 0; a < 360; a += 30) t.drawPixel(cx + (L - b_m(s/10))*b_cos(a)/1000, cy + dy + (L - b_m(s/10))*b_sin(a)/1000, B_TAN_HI);
    }
    b_airtag(t, cx, cy + dy, s*3/5);
}

// SAMSUNG_TAG: Icon Lab pass 4
static void icoSamsungTag(TFT_eSPI& t, int cx, int cy, int s) {
    int s2 = s*4/5;
    b_smarttag(t, cx - s*9/20, cy - s/5, s2, B_FACE, B_WHITE, B_LGREY, B_LGREY);
    b_smarttag(t, cx + s*9/20, cy + s/5, s2, B_GRAPH, B_GRAPH_HI, B_GRAPH_LO, B_GRAPH_HI);
    t.fillRect(cx + s*9/20 - s2*5/8 + b_m(s2/5), cy + s/5 - s2/6, b_m(s2/10), s2*2/3, B_GRAPH_HI);
}

// GOOGLE_TAG: Icon Lab pass 5
static void icoGoogleTag(TFT_eSPI& t, int cx, int cy, int s) {
    int R = s*7/10, y = cy + s/2;
    int ar = s/2, ay = cy - s*4/5, lw = s/5 > 2 ? s/5 : 2;
    int ey = y - R + b_m(s/6);
    // the fold at the top
    b_pie(t, cx, ay, ar, 180, 270, B_GRED);
    b_pie(t, cx, ay, ar, 270, 360, B_GYEL);
    t.fillCircle(cx, ay, ar - lw, BG);
    // the two straps, two colours each
    int my = (ay + ey)/2, lx = cx - ar, rx = cx + ar, mlx = (lx + cx)/2, mrx = (rx + cx)/2;
    b_quad(t, lx, ay, lx + lw, ay, mlx + lw*3/4, my, mlx - lw/4, my, B_GRED);
    b_quad(t, mlx - lw/4, my, mlx + lw*3/4, my, cx + lw/3, ey, cx - lw/3, ey, B_GBLUE);
    b_quad(t, rx - lw, ay, rx, ay, mrx + lw/4, my, mrx - lw*3/4, my, B_GYEL);
    b_quad(t, mrx - lw*3/4, my, mrx + lw/4, my, cx + lw/3, ey, cx - lw/3, ey, B_GGRN);
    // tag
    t.fillCircle(cx + b_m(s/12), y + b_m(s/12), R, ICO_RGB(30,70,160));
    t.fillCircle(cx, y, R, B_GBLUE);
    t.fillCircle(cx - R/4, y - R/4, R/2, ICO_RGB(120,180,255));
    t.fillCircle(cx - R/3, y - R/3, b_m(R/6), B_WHITE);
    t.fillCircle(cx, y - R + b_m(s/5), b_m(s/9), BG);
}

// TILE: Icon Lab pass 4
static void icoTile(TFT_eSPI& t, int cx, int cy, int s) {
    int ss = s*4/5, tx = cx + s/4, ty = cy + s/4;
    int w = ss*8/5, x0 = tx - w/2, y0 = ty - w/2;
    int hx = x0 + ss*7/20, hy = y0 + ss*7/20;
    int rr = s*2/5, rx = hx - rr*3/5, ry = hy - rr*3/5, rw = b_m(s/10);
    // brass key hanging from the ring, down the left side
    int kx = rx - rr*7/10, ky = ry + rr*7/10;
    int kb = b_m(s/4);
    t.fillCircle(kx, ky + kb, kb, B_BRASS_LO);
    t.fillCircle(kx - b_m(s/16), ky + kb - b_m(s/16), kb - b_m(s/16), B_BRASS);
    t.fillCircle(kx, ky + kb/2, b_m(kb/3), BG);
    int bw = b_m(s/6), blen = s;
    t.fillRect(kx - bw/2, ky + kb*2 - 1, bw, blen, B_BRASS);
    t.fillRect(kx - bw/2, ky + kb*2 - 1, b_m(bw/3), blen, B_BRASS_LO + 0);
    for (int k = 0; k < 2; k++) t.fillRect(kx + bw/2, ky + kb*2 + blen*(k+2)/5, b_m(s/8), b_m(s/10), B_BRASS);
    b_ring(t, rx, ry, rr, rw, B_STEEL);
    b_arc(t, rx, ry, rr, 180, 270, B_WHITE);
    b_tile(t, tx, ty, ss, B_FACE, B_WHITE, B_STEEL, B_LGREY);
    t.drawLine(hx - b_m(ss/6), hy, hx, hy - b_m(ss/6), B_STEEL);      // ring through the hole
}

// IBEACON: Icon Lab pass 4
static void icoIbeacon(TFT_eSPI& t, int cx, int cy, int s) {
    int cy0 = cy - s;
    t.fillRect(cx - s*11/10, cy0 - s/5, s*22/10, s/5, B_DGREY);           // ceiling
    t.fillRect(cx - s*11/10, cy0 - b_m(s/12), s*22/10, b_m(s/12), B_LGREY);
    t.fillEllipse(cx, cy0 + s/8, s*3/4, s/4, B_STEEL);
    t.fillEllipse(cx, cy0 + s/12, s*3/4, s/5, B_FACE);
    t.fillEllipse(cx, cy0 + s/5, s/3, b_m(s/10)+1, B_LGREY);
    t.fillCircle(cx, cy0 + s/4, b_m(s/10), B_WAVE);
    b_waves(t, cx, cy0, s/2 + s/6, b_wstep(s), b_wn(s), 45, 135, b_m(s/12));
}

// ---- Gadgets: shared helpers and colours -------------------------------------------
// Group c: META, SKIMMER, RAVEN, DRONE, LISTENER -- five passes each.
// Light comes from the top-left in every drawing.

// ---------------------------------------------------------------- helpers
static inline int c_m(int v){ return v>0?v:1; }          // never below 1 px
static inline int c_e(int v){ return v>1?v:2; }          // ellipse radius >= 2
static void c_quad(TFT_eSPI& t,int x0,int y0,int x1,int y1,int x2,int y2,int x3,int y3,uint16_t c){
    t.fillTriangle(x0,y0,x1,y1,x2,y2,c);
    t.fillTriangle(x0,y0,x2,y2,x3,y3,c);
}
// A thick straight bar from (x0,y0) to (x1,y1), w px wide.
static void c_bar(TFT_eSPI& t,int x0,int y0,int x1,int y1,int w,uint16_t c){
    t.drawLine(x0,y0,x1,y1,c);
    if(w<=1) return;
    const int dx=x1-x0, dy=y1-y0, ax=dx<0?-dx:dx, ay=dy<0?-dy:dy;
    int len = ax>ay ? ax+ay*3/8 : ay+ax*3/8; if(!len) len=1;
    const int px=-dy*w/(2*len), py=dx*w/(2*len);
    c_quad(t,x0+px,y0+py,x1+px,y1+py,x1-px,y1-py,x0-px,y0-py,c);
    if(px==0&&py==0){ t.drawLine(x0+1,y0,x1+1,y1,c); }
}
// A 90-degree arc of radius r round (x,y), bulging toward (ux,uy) (a
// direction scaled to 100, e.g. 100,0 = right, -71,-71 = up-left).
static void c_arc(TFT_eSPI& t,int x,int y,int r,int ux,int uy,uint16_t c){
    const int k[5][2]={{71,-71},{92,-38},{100,0},{92,38},{71,71}};
    int px=0,py=0;
    for(int i=0;i<5;i++){
        const int a=r*k[i][0]/100, b=r*k[i][1]/100;
        const int X=x+(a*ux-b*uy)/100, Y=y+(a*uy+b*ux)/100;
        if(i) t.drawLine(px,py,X,Y,c);
        px=X; py=Y;
    }
}

// ---------------------------------------------------------------- colours
static constexpr uint16_t C_DK   = ICO_RGB(72,72,96);     // darkest readable grey
static constexpr uint16_t C_MID  = ICO_RGB(110,110,150);
static constexpr uint16_t C_HI   = ICO_RGB(150,150,180);
static constexpr uint16_t C_TOP  = ICO_RGB(220,220,255);
static constexpr uint16_t C_WHITE= ICO_RGB(255,255,255);
static constexpr uint16_t C_TINT = ICO_RGB(40,80,90);     // G-15 sunglass lens
static constexpr uint16_t C_TINT2= ICO_RGB(40,110,100);
static constexpr uint16_t C_SHEEN= ICO_RGB(150,190,200);
static constexpr uint16_t C_TORT = ICO_RGB(160,80,30);
static constexpr uint16_t C_TORTD= ICO_RGB(100,40,10);
static constexpr uint16_t C_TORTH= ICO_RGB(230,160,60);
static constexpr uint16_t C_CARD = ICO_RGB(40,100,230);
static constexpr uint16_t C_CARDH= ICO_RGB(120,180,255);
static constexpr uint16_t C_CHIP = ICO_RGB(230,190,60);
static constexpr uint16_t C_PCB  = ICO_RGB(20,150,60);
static constexpr uint16_t C_PCBH = ICO_RGB(100,220,110);
static constexpr uint16_t C_BT   = ICO_RGB(40,170,255);
static constexpr uint16_t C_GLOW = ICO_RGB(60,230,90);
static constexpr uint16_t C_RED  = ICO_RGB(220,40,40);
static constexpr uint16_t C_REDH = ICO_RGB(255,110,90);
static constexpr uint16_t C_REDD = ICO_RGB(140,20,20);
static constexpr uint16_t C_POD  = ICO_RGB(225,225,230);
static constexpr uint16_t C_PODS = ICO_RGB(160,160,180);
static constexpr uint16_t C_AMBER= ICO_RGB(255,200,60);
static constexpr uint16_t C_BANG = ICO_RGB(255,140,30);
static constexpr uint16_t C_BRICK= ICO_RGB(160,70,50);
static constexpr uint16_t C_BRICKD=ICO_RGB(100,40,30);
static constexpr uint16_t C_SOLAR= ICO_RGB(40,60,160);
static constexpr uint16_t C_BIRD = ICO_RGB(80,80,110);
static constexpr uint16_t C_BIRDH= ICO_RGB(120,120,190);
static constexpr uint16_t C_DBODY= ICO_RGB(195,195,205);   // DJI light grey
static constexpr uint16_t C_DSHD = ICO_RGB(130,130,150);
static constexpr uint16_t C_DISC = ICO_RGB(50,50,100);     // spinning prop blur
static constexpr uint16_t C_DRIM = ICO_RGB(120,130,190);
static constexpr uint16_t C_CONE = ICO_RGB(20,80,100);
static constexpr uint16_t C_CYAN = ICO_RGB(0,210,255);
static constexpr uint16_t C_CYAND= ICO_RGB(0,90,200);
static constexpr uint16_t C_SIRI1= ICO_RGB(240,60,200);
static constexpr uint16_t C_SIRI2= ICO_RGB(80,100,255);











// ================================================================ SKIMMER
// A bank card: blue, gold chip, a lit top edge.
static void c_card(TFT_eSPI& t,int x,int y,int w,int h,int s,bool chip){
    t.fillRoundRect(x,y,w,h,c_m(s/10),C_CARD);
    t.drawFastHLine(x+1,y,w-2,C_CARDH);
    t.drawFastVLine(x,y+1,h-2,C_CARDH);
    if(chip){
        const int cw=c_m(w/4), ch=c_m(w/5);
        t.fillRect(x+w/6, y+h/3, cw, ch, C_CHIP);
        if(s>=14) t.drawFastHLine(x+w/6, y+h/3+ch/2, cw, C_TORT);
    }
}
static void c_waves(TFT_eSPI& t,int x,int y,int s,int ux,int uy,uint16_t c,int n){
    for(int i=1;i<=n;i++){
        const int r=i*(s/4+1)+c_m(s/10);
        c_arc(t,x,y,r,ux,uy,c);
        if(s>=20) c_arc(t,x,y,r+1,ux,uy,c);
    }
}











// ================================================================ RAVEN
// A gunshot sensor pod: off-white weatherproof box, a mic grille, whip aerial.
static void c_pod(TFT_eSPI& t,int x,int y,int w,int h,int s){
    t.fillRoundRect(x,y,w,h,c_m(s/8),C_POD);
    t.fillRect(x+w-c_m(w/5),y+c_m(s/12),c_m(w/5),h-2*c_m(s/12),C_PODS);  // shaded side
    t.drawFastHLine(x+2,y,w-4,C_WHITE);
    const int gx=x+w*2/5, gy=y+h/2, gr=c_m(w/5);
    t.fillCircle(gx,gy,gr,C_PODS);
    if(s>=14){
        t.drawPixel(gx,gy,ICO_INK); t.drawPixel(gx-2,gy,ICO_INK); t.drawPixel(gx+2,gy,ICO_INK);
        t.drawPixel(gx,gy-2,ICO_INK); t.drawPixel(gx,gy+2,ICO_INK);
    } else t.drawPixel(gx,gy,ICO_INK);
}
static void c_bang(TFT_eSPI& t,int x,int y,int r){
    t.fillTriangle(x-r,y, x+r,y, x,y-r*2/3, C_BANG);
    t.fillTriangle(x-r,y, x+r,y, x,y+r*2/3, C_BANG);
    t.fillTriangle(x,y-r, x,y+r, x-r*2/3,y, C_BANG);
    t.fillTriangle(x,y-r, x,y+r, x+r*2/3,y, C_BANG);
    t.fillCircle(x,y,c_m(r/3),C_AMBER);
}

// META: Icon Lab pass 4
static void icoMeta(TFT_eSPI& t, int cx, int cy, int s) {
    const int g=s/6, w=s*5/4, h=s, yt=cy-s/3, r=c_m(s/5);
    for(int k=-1;k<=1;k+=2){
        const int x0 = k<0 ? cx-g-w : cx+g;
        t.fillRoundRect(x0, yt, w, h, r, C_MID);
        t.fillRoundRect(x0+c_m(s/6), yt+c_m(s/4), w-2*c_m(s/6), h-c_m(s/4)-c_m(s/6), c_m(s/8), C_TINT);
        t.drawFastHLine(x0+r, yt, w-2*r, C_TOP);
        t.drawLine(x0+w/3, yt+h-c_m(s/6)-1, x0+w/2, yt+c_m(s/4)+1, C_SHEEN);
    }
    t.fillRect(cx-g, yt+c_m(s/12), 2*g, c_m(s/4), C_MID);
    t.drawFastHLine(cx-g, yt+c_m(s/12), 2*g, C_TOP);
    // bigger camera on the left corner
    const int camx=cx-g-w+s/3, camy=yt+s/8;
    t.fillCircle(camx, camy, c_m(s/6), ICO_METAL2);
    t.fillCircle(camx, camy, c_m(s/9), ICO_INK);
    if(s>=14) t.drawPixel(camx-1, camy-1, C_BT);
    // capture light on, with rays
    const int lx=cx+g+w-s/3, ly=yt+s/8, lr=c_m(s/8);
    const int a=lr+c_m(s/8), b=lr+c_m(s/4);
    t.drawLine(lx-a, ly-a, lx-b, ly-b, C_WHITE);
    t.drawLine(lx+a, ly-a, lx+b, ly-b, C_WHITE);
    t.drawLine(lx, ly-a-1, lx, ly-b-c_m(s/10), C_WHITE);
    t.drawLine(lx+a+1, ly, lx+b+c_m(s/10), ly, C_WHITE);
    t.fillCircle(lx, ly, lr+1, C_HI);
    t.fillCircle(lx, ly, lr, C_WHITE);
}

// SKIMMER: Icon Lab pass 4
static void icoSkimmer(TFT_eSPI& t, int cx, int cy, int s) {
    // reader body
    t.fillRoundRect(cx-s, cy-s/3, s*2, s*4/3, c_m(s/5), ICO_METAL);
    t.drawFastHLine(cx-s+2, cy-s/3, s*2-4, ICO_METAL2);
    // the card going in
    c_card(t, cx-s/2, cy-s*5/4, s*5/6, s, s, true);
    t.fillRect(cx-s*2/3, cy-s/3, s*4/3, c_m(s/6), C_MID);              // slot lip
    t.fillRect(cx-s/2-1, cy-s/3+c_m(s/16), s*5/6+2, c_m(s/12), ICO_INK);
    // cut-away window
    const int wx=cx-s*3/4, wy=cy, ww=s*3/2, wh=s*3/4;
    t.fillRect(wx, wy, ww, wh, ICO_INK);
    t.fillRect(wx+c_m(s/10), wy+c_m(s/10), ww-2*c_m(s/10), wh-2*c_m(s/10), C_PCB);
    t.fillRect(wx+ww/4, wy+wh/3, c_m(s/4), c_m(s/4), ICO_INK);         // chip
    if(s>=14){
        t.drawRect(wx+ww/2+1, wy+wh/4, ww/3, wh/2, C_CHIP);            // antenna coil
        t.drawRect(wx+ww/2+3, wy+wh/4+2, ww/3-4, wh/2-4, C_CHIP);
    } else t.drawRect(wx+ww/2+1, wy+wh/4, ww/3, wh/2, C_CHIP);
    c_waves(t, wx+ww, wy+wh/2, s, 100, 0, C_BT, s>=14?2:1);
}

// RAVEN: Icon Lab pass 5
static void icoRaven(TFT_eSPI& t, int cx, int cy, int s) {
    const int px=cx+s/3, pw=c_m(s/6)+1;
    t.fillRect(px, cy-s/2, pw, s*3/2+s/4, ICO_METAL);                  // pole
    t.drawFastVLine(px, cy-s/2, s*3/2+s/4, ICO_METAL2);
    // solar panel, tilted
    c_quad(t, cx-s/3,cy-s, cx+s*5/4,cy-s*5/4, cx+s*5/4,cy-s*3/4, cx-s/3,cy-s/2, C_SOLAR);
    t.drawLine(cx-s/3, cy-s, cx+s*5/4, cy-s*5/4, ICO_METAL2);
    if(s>=14){
        t.drawLine(cx+s/6, cy-s*13/12, cx+s/6, cy-s*7/12, C_BT);
        t.drawLine(cx+s*3/4, cy-s*7/6, cx+s*3/4, cy-s*2/3, C_BT);
        t.drawLine(cx-s/3, cy-s*3/4, cx+s*5/4, cy-s, C_BT);
    }
    // pod on the pole
    c_pod(t, cx-s/3, cy-s/3, s*3/4+pw, s*2/3, s);
    // bang + rings
    c_bang(t, cx-s, cy+s*3/4, c_m(s/4)+1);
    for(int i=1;i<=(s>=14?2:1);i++) c_arc(t, cx-s, cy+s*3/4, i*s/3+s/4, 71, -71, C_AMBER);
}

// DRONE: Icon Lab pass 3
static void icoDrone(TFT_eSPI& t, int cx, int cy, int s) {
    const int ry=2;
    // back pair, a little higher and closer in
    for(int k=-1;k<=1;k+=2){
        const int mx=cx+k*s*3/5, my=cy-s/2;
        t.fillRect(mx-c_m(s/14), my, c_m(s/7), c_m(s/5), C_DK);
        t.fillEllipse(mx, my, s*2/5, ry, C_DISC);
        t.drawFastHLine(mx-s*2/5, my, s*4/5, C_DRIM);
    }
    // front arms + motors
    for(int k=-1;k<=1;k+=2){
        const int mx=cx+k*s*6/5, my=cy-s/4;
        c_bar(t, cx+k*s/3, cy, mx, my+c_m(s/6), c_m(s/8)+1, C_DSHD);
        t.fillRect(mx-c_m(s/10), my, c_m(s/5)+1, c_m(s/4)+1, C_DK);
        t.drawFastVLine(mx-c_m(s/10), my, c_m(s/4)+1, C_HI);
        t.fillEllipse(mx, my, s/2, ry+1, C_DISC);
        t.drawFastHLine(mx-s/2, my, s, C_DRIM);
        t.fillCircle(mx, my+c_m(s/4)+c_m(s/10), c_m(s/12), C_RED);         // nav light
        t.drawFastVLine(mx, my+c_m(s/3)+1, s/2, C_DSHD);                   // leg
    }
    // body
    t.fillRoundRect(cx-s/2, cy-s/4, s, s/2, c_m(s/5), C_DSHD);
    t.fillRoundRect(cx-s/2, cy-s/4, s-c_m(s/10), s/2-c_m(s/10), c_m(s/5), C_DBODY);
    t.drawFastHLine(cx-s/3, cy-s/4, s*2/3, C_WHITE);
    // gimbal camera
    t.fillRect(cx-c_m(s/12), cy+s/4, c_m(s/6), c_m(s/8)+1, C_DK);
    t.fillRoundRect(cx-s/3, cy+s/3, s*2/3, s/2, c_m(s/8), C_DK);
    t.fillCircle(cx, cy+s*7/12, c_m(s/5), ICO_INK);
    t.fillCircle(cx, cy+s*7/12, c_m(s/8), ICO_GLASS);
    t.drawPixel(cx-c_m(s/16), cy+s*7/12-c_m(s/16), C_WHITE);
}

// LISTENER: Icon Lab pass 3
static void icoListener(TFT_eSPI& t, int cx, int cy, int s) {
    const int w=s*3/4, top=cy-s*2/3, h=s*7/4;
    t.fillRoundRect(cx-w, top, 2*w, h, s/2, C_PODS);
    t.fillRoundRect(cx-w, top, 2*w-c_m(s/6), h-c_m(s/8), s/2, C_POD);
    t.fillRoundRect(cx-w+c_m(s/10), top+s/4, c_m(s/6), h/2, c_m(s/12), C_WHITE);  // sheen
    if(s>=14){                                                         // diamond mesh
        for(int k=-6;k<=6;k++){
            const int x0=cx+k*s/4;
            for(int y=top+s/4;y<top+h-s/4;y++){
                const int x1=x0+(y-top)/2, x2=x0-(y-top)/2;
                if(x1>cx-w+2&&x1<cx+w-2&&((y&1)==0)) t.drawPixel(x1,y,C_PODS);
                if(x2>cx-w+2&&x2<cx+w-2&&((y&1)==0)) t.drawPixel(x2,y,C_PODS);
            }
        }
    }
    // glowing top
    const int ty=top+c_m(s/5), rx=w*4/5, ry=c_e(s/4);
    t.fillEllipse(cx, ty, rx, ry, C_DK);
    t.fillEllipse(cx-rx/4, ty, c_e(rx/2), c_e(ry*2/3), C_SIRI1);
    t.fillEllipse(cx+rx/4, ty, c_e(rx/2), c_e(ry*2/3), C_SIRI2);
    t.fillEllipse(cx, ty, c_e(rx/3), c_e(ry/2), C_CYAN);
    t.drawPixel(cx, ty, C_WHITE);
}

// ---- Networks: shared helpers and colours ------------------------------------------
// Group d: DEAUTH, EVILTWIN, HACKER, LORAWAN, MINE.
// Helpers are prefixed d_. Everything scales from s; detail that would turn
// to mush at s=8 is gated on s.

static constexpr uint16_t
  D_RED=ICO_RGB(235,40,40), D_RED_HI=ICO_RGB(255,130,110), D_RED_LO=ICO_RGB(150,20,30),
  D_ORG=ICO_RGB(255,140,0), D_ORG_HI=ICO_RGB(255,200,80), D_ORG_LO=ICO_RGB(180,80,0),
  D_WHT=ICO_RGB(240,240,245), D_WHT_LO=ICO_RGB(170,170,190), D_GRY=ICO_RGB(120,120,140),
  D_DGRY=ICO_RGB(80,80,95),
  D_AMB=ICO_RGB(255,180,0), D_AMB_HI=ICO_RGB(255,235,130), D_AMB_LO=ICO_RGB(190,110,0),
  D_GRN=ICO_RGB(70,220,90), D_GRN_HI=ICO_RGB(160,255,150), D_GRN_LO=ICO_RGB(30,140,50),
  D_PCB=ICO_RGB(20,130,60), D_YEL=ICO_RGB(255,220,40),
  D_BRICK=ICO_RGB(190,70,50), D_BRICK_HI=ICO_RGB(235,120,80), D_BRICK_LO=ICO_RGB(130,40,30);

static inline int d_m1(int v){ return v>0?v:1; }
static int d_isqrt(int v){ if(v<=0) return 0; int r=0; while((r+1)*(r+1)<=v) r++; return r; }

// A 90-degree band of a ring (radii ri..ro-1) around (ox,oy), opening
// toward dir: 0 up, 1 right, 2 down, 3 left. Drawn as runs, not pixels.
// sides: 1 = only the clockwise half, 2 = only the other half, 3 = both.
static void d_arc(TFT_eSPI& t,int ox,int oy,int ri,int ro,int dir,uint16_t c,int sides=3,int wn=1,int wd=1){
    if(ri<0) ri=0;
    for(int a=0;a<ro;a++){
        int xo=d_isqrt(ro*ro-1-a*a);
        int xi=0; if(a<ri){ int v=ri*ri-a*a; xi=d_isqrt(v); if(xi*xi<v) xi++; }
        int xe = xo<a*wn/wd?xo:a*wn/wd;
        if(xi>xe) continue;
        int len=xe-xi+1;
        bool p=sides&1, m=sides&2;
        switch(dir){
          case 0: if(p) t.drawFastHLine(ox+xi,oy-a,len,c); if(m) t.drawFastHLine(ox-xe,oy-a,len,c); break;
          case 2: if(m) t.drawFastHLine(ox+xi,oy+a,len,c); if(p) t.drawFastHLine(ox-xe,oy+a,len,c); break;
          case 1: if(p) t.drawFastVLine(ox+a,oy+xi,len,c); if(m) t.drawFastVLine(ox+a,oy-xe,len,c); break;
          default:if(m) t.drawFastVLine(ox-a,oy+xi,len,c); if(p) t.drawFastVLine(ox-a,oy-xe,len,c); break;
        }
    }
}
// A clean filled disc (no single-pixel nubs at the four extremes).
static void d_disc(TFT_eSPI& t,int x,int y,int r,uint16_t c){
    if(r<=1){ t.drawFastHLine(x-r,y,2*r+1,c); t.drawFastVLine(x,y-r,2*r+1,c); return; }
    for(int dy=-r;dy<=r;dy++){ int w=d_isqrt(r*r+r-dy*dy); t.drawFastHLine(x-w,y+dy,2*w+1,c); }
}
// The WiFi sign: a dot at (ox,oy) and its bands, R = outer radius.
// Big: three thick bands. Middle: two. Tiny: two one-pixel arcs, opened a
// little wider so they still bend. Every size keeps its gaps.
static void d_wifi(TFT_eSPI& t,int ox,int oy,int R,uint16_t c,int sides=3){
    if(R>=14){
        int p=R*2/7; if(p<4) p=4;
        int th=p/2, dr=R/7; if(dr<1) dr=1;
        if(sides==3) d_disc(t,ox,oy,dr,c); else d_arc(t,ox,oy,0,dr+1,0,c,sides);
        for(int k=0;k<3;k++) d_arc(t,ox,oy,R-k*p-th,R-k*p,0,c,sides);
    } else if(R>=9){
        if(sides==3) d_disc(t,ox,oy,1,c); else d_arc(t,ox,oy,0,2,0,c,sides);
        d_arc(t,ox,oy,R*2/5,R*2/5+2,0,c,sides,3,2);
        d_arc(t,ox,oy,R-2,R,0,c,sides,3,2);
    } else if(R>=5){
        t.drawPixel(ox,oy,c);
        d_arc(t,ox,oy,R/2,R/2+1,0,c,sides,3,2);
        d_arc(t,ox,oy,R-1,R,0,c,sides,3,2);
    } else {
        t.drawPixel(ox,oy,c);
        d_arc(t,ox,oy,R-1,R,0,c,sides,3,2);
    }
}
// Lightning bolt, half-height h.
static void d_bolt(TFT_eSPI& t,int x,int y,int h,uint16_t c){
    t.fillTriangle(x+h*3/10,y-h, x-h*4/10,y+h/10, x,y+h/10, c);
    t.fillTriangle(x-h*3/10,y+h, x+h*5/10,y-h*2/10, x+h/10,y-h*2/10, c);
}
// Five-point star, outer radius r, inner ri.
static void d_star(TFT_eSPI& t,int x,int y,int r,int ri,uint16_t c){
    const int ox[5]={0,951,588,-588,-951}, oy[5]={-1000,-309,809,809,-309};
    const int ix[5]={588,951,0,-951,-588}, iy[5]={-809,309,1000,309,-809};
    for(int i=0;i<5;i++){
        int j=(i+4)%5;
        t.fillTriangle(x,y, x+r*ox[i]/1000,y+r*oy[i]/1000, x+ri*ix[i]/1000,y+ri*iy[i]/1000, c);
        t.fillTriangle(x,y, x+r*ox[i]/1000,y+r*oy[i]/1000, x+ri*ix[j]/1000,y+ri*iy[j]/1000, c);
    }
}
// Home router front view: box (x..x+w, y..y+h) with two aerials of height ant.
static void d_router(TFT_eSPI& t,int x,int y,int w,int h,int ant,uint16_t body,uint16_t hi,uint16_t lo,uint16_t led,int s){
    int aw=d_m1(s/7);
    if(ant>0){
        t.fillRect(x+w/6-aw/2,y-ant,aw,ant,ICO_METAL);
        t.fillRect(x+w-w/6-aw/2,y-ant,aw,ant,ICO_METAL);
        if(aw>2){ t.drawFastVLine(x+w/6-aw/2,y-ant,ant,ICO_METAL2); t.drawFastVLine(x+w-w/6-aw/2,y-ant,ant,ICO_METAL2); }
        t.fillRect(x+w/6-aw/2,y-ant,aw,d_m1(aw),SHELL_LO);
        t.fillRect(x+w-w/6-aw/2,y-ant,aw,d_m1(aw),SHELL_LO);
    }
    int r=d_m1(h/4);
    t.fillRoundRect(x,y,w,h,r,lo);
    t.fillRoundRect(x,y,w,h-d_m1(h/4),r,body);
    t.drawFastHLine(x+r,y,w-2*r,hi);
    if(s>=14) t.drawFastHLine(x+r,y+1,w-2*r,hi);
    int n=4, ly=y+h/2-(s>=14?1:0), lr=d_m1(s/14);
    for(int i=0;i<n;i++){
        int lx=x+w/4+i*(w/2)/(n-1);
        int ls=s/10<1?1:s/10; t.fillRect(lx-ls/2,ly,ls+(s>=20),ls,led); (void)lr;
    }
}





// ---- Flipper Zero, traced from the product photo (passes 6-9) ----
// Every point is in the photo's own pixels (the 2000x2000 product shot:
// body x 125..1855, y 610..1340). d_fzpt scales them to s, and can turn
// them for the tilted pass. Greys picked to stay neutral in the 8-bit frame.
static constexpr uint16_t D_FZT=ICO_RGB(180,180,170), D_FZS=ICO_RGB(75,75,90),
  D_FZSIDE=ICO_RGB(219,219,170), D_FZLCD=ICO_RGB(255,150,90), D_FZMARK=ICO_RGB(200,80,0),
  D_FZPAD=ICO_RGB(240,100,30), D_FZPADLO=ICO_RGB(180,50,0), D_FZPADHI=ICO_RGB(255,200,130),
  D_FZLED=ICO_RGB(120,230,120), D_FZGLOW=ICO_RGB(255,190,120);
struct d_FZ { int cx,cy,s,cn,sn,dn; };
static int d_rdiv(int a,int b){ return a>=0?(a+b/2)/b:-((-a+b/2)/b); }
static void d_fzpt(const d_FZ& f,int px,int py,int& x,int& y){
    int u=(px-990)*f.s*6, v=(py-975)*f.s*6;                    // /4325 = photo px -> icon px
    x=f.cx+d_rdiv(u*f.cn-v*f.sn,4325*f.dn); y=f.cy+d_rdiv(u*f.sn+v*f.cn,4325*f.dn);
}
static int d_fzr(const d_FZ& f,int pr){ int r=d_rdiv(pr*f.s*6,4325); return r<1?1:r; }
// Convex outline, fanned from its first point; (ox,oy) nudges it in screen pixels.
static void d_fzpoly(TFT_eSPI& t,const d_FZ& f,const int* p,int n,uint16_t c,int ox=0,int oy=0){
    int x0,y0,xa,ya,xb,yb; d_fzpt(f,p[0],p[1],x0,y0); x0+=ox; y0+=oy;
    for(int i=1;i+1<n;i++){
        d_fzpt(f,p[2*i],p[2*i+1],xa,ya); d_fzpt(f,p[2*i+2],p[2*i+3],xb,yb);
        t.fillTriangle(x0,y0,xa+ox,ya+oy,xb+ox,yb+oy,c);
        t.drawLine(x0,y0,xb+ox,yb+oy,c);                                   // no hairline seams
    }
}
static void d_fzedge(TFT_eSPI& t,const d_FZ& f,const int* p,int n,uint16_t c){
    for(int i=0;i<n;i++){ int j=(i+1)%n, x0,y0,x1,y1;
        d_fzpt(f,p[2*i],p[2*i+1],x0,y0); d_fzpt(f,p[2*j],p[2*j+1],x1,y1); t.drawLine(x0,y0,x1,y1,c); }
}
static void d_fzline(TFT_eSPI& t,const d_FZ& f,int ax,int ay,int bx,int by,uint16_t c){
    int x0,y0,x1,y1; d_fzpt(f,ax,ay,x0,y0); d_fzpt(f,bx,by,x1,y1); t.drawLine(x0,y0,x1,y1,c);
}
static void d_fzdisc(TFT_eSPI& t,const d_FZ& f,int px,int py,int r,uint16_t c,int dx=0,int dy=0){
    int x,y; d_fzpt(f,px,py,x,y); d_disc(t,x+dx,y+dy,r,c);
}
// The outline: long chamfer top-left to a flat left tip, short chamfer
// back to the bottom, a bevelled (not round) top-right, square right end.
static const int D_FZ_BODY[16]={350,610, 1610,610, 1855,880, 1855,1310, 1825,1340, 330,1340, 125,1080, 125,940};
static const int D_FZ_TOP[12] ={350,610, 1610,610, 1855,880, 1855,1040, 125,1040, 125,940};
static const int D_FZ_FACET[10]={125,1040, 215,1040, 420,1340, 330,1340, 125,1080};
static const int D_FZ_LCD[16]  ={570,655, 1170,655, 1200,685, 1200,973, 1170,1003, 570,1003, 540,973, 540,685};
static const int D_FZ_LCDS[16] ={570,655, 1060,655, 1090,685, 1090,973, 1060,1003, 570,1003, 540,973, 540,685}; // small sizes: keep a gap to the pad
static const int D_FZ_FLAT[16] ={410,610, 1650,610, 1855,800, 1855,1300, 1815,1340, 410,1340, 125,1050, 125,900};
// Everything on the face. glow: brighter screen with light coming off it.
static void d_fzface(TFT_eSPI& t,const d_FZ& f,bool glow,bool bold){
    int s=f.s;
    // The LCD runs SquachWare: a vaporwave sunset over a neon grid.
    const uint16_t SW_BG=ICO_RGB(30,0,52), SW_PINK=ICO_RGB(255,45,120), SW_GOLD=ICO_RGB(255,200,90),
                   SW_CYAN=ICO_RGB(0,255,245), SW_PURP=ICO_RGB(180,0,255);
    d_fzpoly(t,f,s>=14?D_FZ_LCD:D_FZ_LCDS,8,glow?ICO_RGB(70,10,100):SW_BG);
    if(s>=14) d_fzedge(t,f,D_FZ_LCD,8,D_FZT);                                // thin bezel
    int lx0,ly0,lx1,ly1; d_fzpt(f,575,668,lx0,ly0); d_fzpt(f,s>=14?1165:1055,990,lx1,ly1);
    const int lw=lx1-lx0, lh=ly1-ly0;
    if(lw>=6 && lh>=4){
        const int hz=ly0+lh*58/100, cxs=lx0+lw/2;
        // the sun: striped bands, gold at the top to pink at the horizon
        const int r=lh*42/100>1?lh*42/100:1;
        for(int y=hz-r;y<hz;y++){
            const int dy=hz-y; int hw=0; while((hw+1)*(hw+1)+dy*dy<=r*r) hw++;
            const bool gap=lh>=20 && y>hz-r*55/100 && ((hz-y)%(lh>=40?4:3)==0);
            if(!gap && hw>0) t.drawFastHLine(cxs-hw,y,2*hw+1,(hz-y)>r/2?SW_GOLD:SW_PINK);
        }
        // the grid: lines that crowd toward the horizon, and spokes from the middle
        t.drawFastHLine(lx0,hz,lw,SW_CYAN);
        if(lh>=12){
            for(int k=1;k<5;k++){ const int y=hz+(ly1-hz)*k*k/16; if(y<ly1) t.drawFastHLine(lx0,y,lw,SW_PURP); }
            for(int k=-4;k<=4;k++){ const int xb=cxs+k*lw/5; t.drawLine(cxs+k*lw/14,hz,xb,ly1-1,SW_PURP); }
            t.drawFastHLine(lx0,hz,lw,SW_CYAN);
        }
        // the status bar, in SquachWare pink
        if(lh>=16) t.drawFastHLine(lx0+1,ly0+1,lw/3,SW_PINK);
    }
    if(s>=14) d_fzdisc(t,f,1248,983,1,D_FZLED);
    else if(s>=10){ int x,y; d_fzpt(f,1248,990,x,y); t.drawPixel(x,y,D_FZLED); }
    // D-pad: a big solid orange disc in a pale recess, four arrows, raised OK
    int R=d_fzr(f,172); (void)bold;
    if(s>=14) d_fzdisc(t,f,1410,827,R+1,D_FZT);
    if(s>=14) d_fzdisc(t,f,1410,827,R,D_FZPADLO,1,1);
    d_fzdisc(t,f,1410,827,R,D_FZPAD);
    if(s>=20){
        const int ar[4][6]={{1410,700,1380,750,1440,750},{1410,955,1380,905,1440,905},
                            {1282,827,1332,797,1332,857},{1538,827,1488,797,1488,857}};
        for(int i=0;i<4;i++){
            int x0,y0,x1,y1,x2,y2;
            d_fzpt(f,ar[i][0],ar[i][1],x0,y0); d_fzpt(f,ar[i][2],ar[i][3],x1,y1); d_fzpt(f,ar[i][4],ar[i][5],x2,y2);
            t.fillTriangle(x0,y0,x1,y1,x2,y2,D_FZPADHI);
        }
        int ok=d_fzr(f,62);
        d_fzdisc(t,f,1410,827,ok+1,D_FZPADLO);
        d_fzdisc(t,f,1410,827,ok,D_FZPAD,-(ok>2),-(ok>2));
        if(ok>2) d_fzdisc(t,f,1410,827,1,D_FZPADHI,-ok/2,-ok/2);
    } else {
        int x,y; d_fzpt(f,1410,827,x,y);
        if(s>=14){ t.fillRect(x-1,y-1,2,2,D_FZPADHI); t.drawPixel(x,y,D_FZPADLO); }
        else t.drawPixel(x,y,D_FZPADHI);
    }
    // BACK: smaller orange disc off the pad's lower right
    int br=d_fzr(f,57); if(bold && br<2) br=2;
    if(br>=2){
        if(s>=14) d_fzdisc(t,f,1688,941,br,D_FZPADLO,1,1);
        d_fzdisc(t,f,1688,941,br,D_FZPAD);
    } else { int x,y; d_fzpt(f,1688,941,x,y); t.fillRect(x-1,y-1,2,2,D_FZPAD); if(s>=14) t.drawPixel(x,y+1,D_FZPADLO); }
    if(br>=3){                                                              // its little return arrow
        int x,y; d_fzpt(f,1688,941,x,y);
        t.drawFastHLine(x-br/2,y-br/3,br/2+1,D_FZPADHI);
        t.drawFastVLine(x+1,y-br/3,br/2,D_FZPADHI);
        t.drawFastHLine(x-br/2,y-br/3+br/2,br/2+2,D_FZPADHI);
        t.drawPixel(x-br/2+1,y-br/3-1,D_FZPADHI); t.drawPixel(x-br/2+1,y-br/3+1,D_FZPADHI);
    }
}
// mode 0: as photographed (top face over the thicker side band)
// mode 1: flat front, one face; mode 2: sticker; mode 3: glowing
static void d_fzdraw(TFT_eSPI& t,const d_FZ& f,int mode){
    int s=f.s;
    if(mode==2){
        int g=s/10<1?1:s/10;
        for(int dx=-2*g;dx<=2*g;dx+=g) for(int dy=-2*g;dy<=2*g;dy+=g)
            if(dx*dx+dy*dy<=5*g*g) d_fzpoly(t,f,D_FZ_BODY,8,D_WHT,dx,dy);    // die-cut white margin
        for(int dx=-g;dx<=g;dx+=g) for(int dy=-g;dy<=g;dy+=g)
            d_fzpoly(t,f,D_FZ_BODY,8,D_FZS,dx,dy);                            // dark outline
    }
    if(mode==1){
        // straight on: the face alone, pointed at both left corners, controls centred
        d_fzpoly(t,f,D_FZ_FLAT,8,D_FZT,0,1);
        d_fzpoly(t,f,D_FZ_FLAT,8,D_WHT);
        if(s>=14) d_fzedge(t,f,D_FZ_FLAT,8,D_FZT);
        d_FZ g=f; g.cy+=d_rdiv(145*s*6,4325);
        d_fzface(t,g,false,false);
        return;
    } else {
        d_fzpoly(t,f,D_FZ_BODY,8,D_FZT,0,1);                                    // shadowed underside
        d_fzpoly(t,f,D_FZ_BODY,8,D_WHT);                                        // side band
        d_fzpoly(t,f,D_FZ_FACET,5,D_FZT);                                       // sloped lower-left
        d_fzline(t,f,125,1040,1855,1040,D_FZT);                                 // top/side crease
        if(s>=14) d_fzline(t,f,410,640,170,960,D_FZT);                          // chamfer crease
        if(s>=20){
            d_fzline(t,f,720,1150,1380,1150,D_FZPAD);                           // where the name sits
            d_fzline(t,f,1330,1270,1530,1270,D_FZT);                            // SD slot
        }
    }
    d_fzface(t,f,mode==3,mode==2);
    if(mode==3 && s>=12){
        const int ry[3][4]={{690,600,640,500},{870,600,870,470},{1050,600,1100,500}};
        for(int i=0;i<3;i++) d_fzline(t,f,ry[i][0],ry[i][1],ry[i][2],ry[i][3],D_ORG_HI);
    }
}

// DEAUTH: Icon Lab pass 1
static void icoDeauth(TFT_eSPI& t, int cx, int cy, int s) {
    int R=s*17/10, oy=cy+s*7/10, g=d_m1(s/7);
    d_wifi(t,cx-g,oy,R,ICO_LENS,2);
    d_wifi(t,cx+g,oy+(s>=12?s/4:1),R,ICO_LENS,1);
    int h=s*19/20, by=cy-s/6;
    d_bolt(t,cx-1,by,h,BG); d_bolt(t,cx+1,by,h,BG);
    if(s>=12){ d_bolt(t,cx,by-1,h,BG); d_bolt(t,cx,by+1,h,BG); }
    d_bolt(t,cx,by,h,ICO_LED);
    if(s>=14){ d_bolt(t,cx-d_m1(s/20),by,h*2/3,ICO_SHEEN); d_bolt(t,cx,by,h*2/3,ICO_LED); }
}

// EVILTWIN: Icon Lab pass 1
static void icoEviltwin(TFT_eSPI& t, int cx, int cy, int s) {
    int w=s*4/5, h=s/2, y=cy+s/5;
    d_router(t,cx-s/2-w/2-s/10,y,w,h,s*3/5,D_WHT,ICO_SHEEN,D_WHT_LO,ICO_LENS,s);
    int x=cx+s/2-w/2+s/10;
    d_router(t,x,y,w,h,0,D_WHT,ICO_SHEEN,D_WHT_LO,D_RED,s);
    // horns: a fat base that bends outward, then hooks back in to a point
    int hb=s/6<1?1:s/6;
    for(int sd=-1;sd<=1;sd+=2){
        int x0= sd<0 ? x+w/4 : x+w-w/4;
        int ex=x0+sd*hb*2, ey=y-s/4;
        t.fillTriangle(x0-hb,y,x0+hb,y,ex,ey,D_RED);
        t.fillTriangle(x0-hb/2,y,ex,ey,x0+sd*hb,y-s/6,D_RED);
        t.fillTriangle(ex-hb/2-1,ey+1,ex+hb/2+1,ey+1,x0+sd*hb,y-s/2,D_RED);
        if(s>=14) t.drawLine(x0-sd*hb/2,y-1,ex-sd,ey,D_RED_HI);
    }
    // the same name under both
    int ny=y+h+d_m1(s/6);
    t.fillRect(cx-s/2-w/2-s/10,ny,w,d_m1(s/6),ICO_PLASTIC);
    t.fillRect(x,ny,w,d_m1(s/6),ICO_PLASTIC);
    if(s>=14){ t.drawFastHLine(cx-s/2-w/2-s/10+2,ny+d_m1(s/12),w-4,SHELL_LO); t.drawFastHLine(x+2,ny+d_m1(s/12),w-4,SHELL_LO); }
}

// HACKER: Icon Lab pass 6
static void icoHacker(TFT_eSPI& t, int cx, int cy, int s) {
    d_FZ f={cx,cy,s,1,0,1};
    d_fzdraw(t,f,0);
}

// LORAWAN: Icon Lab pass 1
static void icoLorawan(TFT_eSPI& t, int cx, int cy, int s) {
    // the house: wall, then a steep roof
    int ey=cy+s*3/5, ry=cy+s/10, hw=s;
    t.fillRect(cx-hw*3/4,ey,hw*3/2,cy+s*11/10-ey,D_WHT_LO);
    t.fillRect(cx-hw*3/4,ey,d_m1(s/10),cy+s*11/10-ey,D_WHT);
    t.fillRect(cx+s/6,ey+s/6,s/4<2?2:s/4,s/4<2?2:s/4,ICO_LED);             // lit window
    t.fillTriangle(cx-hw,ey+1,cx,ry,cx,ey+1,D_BRICK_HI);
    t.fillTriangle(cx+hw,ey+1,cx,ry,cx,ey+1,D_BRICK);
    t.fillRect(cx-hw,ey,2*hw+1,d_m1(s/10),D_BRICK_LO);
    // mast from the ridge
    int mw=s/7<2?2:s/7, top=cy-s;
    t.fillRect(cx-mw/2,top,mw,ry-top+1,ICO_METAL);
    t.drawFastVLine(cx-mw/2,top,ry-top,ICO_METAL2);
    // gateway box clamped on
    int gy=cy-s*2/5;
    t.fillRect(cx+mw/2,gy,s*3/10+1,s*2/5,D_WHT);
    t.fillRect(cx+mw/2,gy+s*2/5-d_m1(s/12),s*3/10+1,d_m1(s/12),D_WHT_LO);
    t.fillRect(cx+mw/2+s/10,gy+s/8,d_m1(s/12),d_m1(s/12),D_GRN);
    // tip and radio
    d_disc(t,cx,top,d_m1(s/8),D_GRN_HI);
    int w=s/9<1?1:s/9;
    for(int k=1;k<=2;k++){
        d_arc(t,cx,top+s/8,k*s*2/5,k*s*2/5+w,1,D_GRN);
        d_arc(t,cx,top+s/8,k*s*2/5,k*s*2/5+w,3,D_GRN);
    }
}

// MINE: Icon Lab pass 2
static void icoMine(TFT_eSPI& t, int cx, int cy, int s) {
    d_wifi(t,cx-s/5,cy+s*4/5,s*8/5,ICO_LENS);
    int x=cx+s*7/10, y=cy-s*3/5, r=s*11/20;
    d_star(t,x,y,r+d_m1(s/6),(r+d_m1(s/6))/2,BG);
    d_star(t,x,y+1,r,r/2,D_AMB_LO);
    d_star(t,x,y,r,r/2,D_AMB);
    if(s>=14) d_star(t,x-1,y-1,r/2,r/4,D_AMB_HI);
}

void drawTypeIcon(TFT_eSPI& t, DetectionType type, int cx, int cy, int s) {
    switch (type) {
    case DetectionType::FLOCK: icoFlock(t, cx, cy, s); break;
    case DetectionType::AXON: icoAxon(t, cx, cy, s); break;
    case DetectionType::META: icoMeta(t, cx, cy, s); break;
    case DetectionType::SKIMMER: icoSkimmer(t, cx, cy, s); break;
    case DetectionType::RAVEN: icoRaven(t, cx, cy, s); break;
    case DetectionType::AIRTAG: icoAirtag(t, cx, cy, s); break;
    case DetectionType::DRONE: icoDrone(t, cx, cy, s); break;
    case DetectionType::ALPR: icoAlpr(t, cx, cy, s); break;
    case DetectionType::CAMERA: icoCamera(t, cx, cy, s); break;
    case DetectionType::SAMSUNG_TAG: icoSamsungTag(t, cx, cy, s); break;
    case DetectionType::GOOGLE_TAG: icoGoogleTag(t, cx, cy, s); break;
    case DetectionType::TILE: icoTile(t, cx, cy, s); break;
    case DetectionType::RING: icoRing(t, cx, cy, s); break;
    case DetectionType::DEAUTH: icoDeauth(t, cx, cy, s); break;
    case DetectionType::EVILTWIN: icoEviltwin(t, cx, cy, s); break;
    case DetectionType::IBEACON: icoIbeacon(t, cx, cy, s); break;
    case DetectionType::HACKER: icoHacker(t, cx, cy, s); break;
    case DetectionType::LORAWAN: icoLorawan(t, cx, cy, s); break;
    case DetectionType::MINE: icoMine(t, cx, cy, s); break;
    case DetectionType::LISTENER: icoListener(t, cx, cy, s); break;
    default:
        t.drawCircle(cx,cy,s,ICO_METAL);
        t.drawCircle(cx,cy,s-1,ICO_METAL);
        t.setTextSize(3); t.setTextColor(ICO_METAL2,BG);
        t.setCursor(cx-8,cy-12); t.print("?");
        break;
    }
}

// ---- the hacker gadgets that are not a Flipper -------------------------------------
// HACKER covers several gadgets, and a Pwnagotchi drawn as a Flipper is
// confusing. These are the others, for screens that know which one it is.
// Same convention: s is a half-size; each reaches about 1.3s across and
// 1.1s up and down.
static int g_m1(int v) { return v < 1 ? 1 : v; }
static void g_arc(TFT_eSPI& t, int cx, int cy, int r, float a0, float a1, uint16_t c, int th) {
    const int steps = g_m1((int)((a1 - a0) * r));
    for (int i = 0; i <= steps; i++) {
        const float a = a0 + (a1 - a0) * i / steps;
        const int x = cx + (int)(cosf(a) * r), y = cy + (int)(sinf(a) * r);
        if (th <= 1) t.drawPixel(x, y, c); else t.fillRect(x - th / 2, y - th / 2, th, th, c);
    }
}
// PWNAGOTCHI: a little green board with an e-ink face.
static void icoPwnagotchi(TFT_eSPI& t, int cx, int cy, int s) {
    const int w = s * 26 / 10, h = s * 17 / 10, x = cx - w / 2, y = cy - h / 2, r = g_m1(s / 6);
    t.fillRoundRect(x, y + g_m1(s / 12), w, h, r, ICO_RGB(12, 60, 30));                    // its shadow
    t.fillRoundRect(x, y, w, h, r, ICO_RGB(34, 130, 64));
    t.drawRoundRect(x, y, w, h, r, ICO_RGB(18, 80, 40));
    const int sx = x + s * 2 / 10, sy = y + s * 2 / 10, sw = w - s * 4 / 10, sh = h - s * 6 / 10;
    t.fillRect(sx, sy, sw, sh, ICO_RGB(226, 228, 214));                                      // the e-ink screen
    t.drawRect(sx, sy, sw, sh, ICO_RGB(70, 72, 66));
    const uint16_t ink = ICO_RGB(30, 32, 36);
    const int ey = sy + sh * 38 / 100, ew = g_m1(s * 2 / 10), eh = g_m1(s * 22 / 100);
    t.fillRect(sx + sw * 28 / 100 - ew / 2, ey - eh / 2, ew, eh, ink);                       // eyes
    t.fillRect(sx + sw * 72 / 100 - ew / 2, ey - eh / 2, ew, eh, ink);
    g_arc(t, sx + sw / 2, sy + sh * 42 / 100, g_m1(sw * 22 / 100), 0.5f, 2.64f, ink, g_m1(s / 12));   // the smile
    for (int px = x + s * 3 / 10; px < x + w - s * 2 / 10; px += g_m1(s / 4))                // the header pins
        t.fillRect(px, y + h - s * 3 / 10, g_m1(s / 9), g_m1(s / 9), ICO_RGB(220, 180, 60));
}
// PINEAPPLE: the Hak5 WiFi Pineapple's fruit, with its antennas.
static void icoPineapple(TFT_eSPI& t, int cx, int cy, int s) {
    const uint16_t ant = ICO_RGB(40, 42, 50), tip = ICO_RGB(120, 124, 140);
    const int th = g_m1(s / 9);
    for (int sd = -1; sd <= 1; sd += 2) {                                                     // the antennas
        const int x0 = cx + sd * s * 7 / 10, y0 = cy + s * 6 / 10, x1 = cx + sd * s * 12 / 10, y1 = cy - s * 9 / 10;
        for (int k = 0; k < th; k++) t.drawLine(x0 + k, y0, x1 + k, y1, ant);
        t.fillCircle(x1, y1, g_m1(s / 8), tip);
    }
    const int fy = cy + s * 25 / 100, rx = s * 6 / 10, ry = s * 78 / 100;
    t.fillTriangle(cx, fy - ry - s * 4 / 10, cx - s * 4 / 10, fy - ry + s / 10, cx + s * 4 / 10, fy - ry + s / 10, ICO_RGB(52, 170, 70));  // the crown
    t.fillTriangle(cx - s * 45 / 100, fy - ry - s * 2 / 10, cx - s / 10, fy - ry + s / 6, cx - s * 4 / 10, fy - ry + s / 5, ICO_RGB(40, 140, 56));
    t.fillTriangle(cx + s * 45 / 100, fy - ry - s * 2 / 10, cx + s / 10, fy - ry + s / 6, cx + s * 4 / 10, fy - ry + s / 5, ICO_RGB(40, 140, 56));
    t.fillEllipse(cx, fy, rx, ry, ICO_RGB(236, 176, 40));                                     // the fruit
    t.drawEllipse(cx, fy, rx, ry, ICO_RGB(170, 110, 20));
    const int st = g_m1(s / 4);
    for (int yy = fy - ry + st; yy < fy + ry; yy += st)                                       // its diamonds
        for (int xx = cx - rx + ((yy / st) & 1 ? st / 2 : 0); xx < cx + rx; xx += st) {
            const float u = (xx - cx) / (float)rx, v = (yy - fy) / (float)ry;
            if (u * u + v * v < 0.8f) t.fillRect(xx, yy, g_m1(s / 12), g_m1(s / 12), ICO_RGB(170, 110, 20));
        }
}
// DEAUTHER: a small blue board, its screen showing WiFi crossed out.
static void icoDeauther(TFT_eSPI& t, int cx, int cy, int s) {
    const int w = s * 24 / 10, h = s * 15 / 10, x = cx - w / 2, y = cy - h / 2 + s / 6, r = g_m1(s / 8);
    for (int i = 0; i < 4; i++) {                                                             // the antenna trace
        const int ax = x + w - s * 3 / 10 - i * g_m1(s / 6), ay = y - s * 3 / 10 + (i & 1) * g_m1(s / 5);
        t.fillRect(ax, ay, g_m1(s / 6), g_m1(s / 10), ICO_RGB(220, 180, 60));
    }
    t.fillRoundRect(x, y, w, h, r, ICO_RGB(24, 44, 120));
    t.drawRoundRect(x, y, w, h, r, ICO_RGB(12, 24, 70));
    const int ox = x + s * 25 / 100, oy = y + s * 2 / 10, ow = w - s * 75 / 100, oh = h - s * 4 / 10;
    t.fillRect(ox, oy, ow, oh, ICO_RGB(6, 8, 14));                                            // the little screen
    const int wx = ox + ow / 2, wy = oy + oh * 85 / 100, th = g_m1(s / 10);
    for (int k = 1; k <= 3; k++) g_arc(t, wx, wy, oh * k * 26 / 100, -2.45f, -0.69f, ICO_RGB(56, 232, 255), th);
    t.fillRect(wx - th, wy - th, 2 * th, 2 * th, ICO_RGB(56, 232, 255));
    const uint16_t red = ICO_RGB(255, 60, 60); const int xs = oh * 45 / 100, xc = oy + oh / 2;
    for (int k = -th / 2; k <= th / 2; k++) { t.drawLine(wx - xs + k, xc - xs, wx + xs + k, xc + xs, red); t.drawLine(wx + xs + k, xc - xs, wx - xs + k, xc + xs, red); }
    t.fillRect(x + w - s * 4 / 10, y + h - s * 3 / 10, g_m1(s / 7), g_m1(s / 7), ICO_RGB(255, 80, 80));   // its LED
}
// WARDRIVER: a car with WiFi rising off its roof.
static void icoWardriver(TFT_eSPI& t, int cx, int cy, int s) {
    const uint16_t body = ICO_RGB(220, 64, 110), dark = ICO_RGB(140, 30, 70), glass = ICO_RGB(150, 220, 255);
    const int by = cy + s * 2 / 10, bw = s * 25 / 10, bh = s * 55 / 100;
    t.fillRoundRect(cx - bw / 2, by, bw, bh, g_m1(s / 5), body);                               // the body
    t.fillRect(cx - bw / 2, by + bh - g_m1(s / 8), bw, g_m1(s / 8), dark);
    const int ry = by - s * 4 / 10, rw = s * 12 / 10;                                         // the cabin
    t.fillTriangle(cx - rw / 2 - s * 3 / 10, by, cx - rw / 2, ry, cx - rw / 2, by, body);
    t.fillTriangle(cx + rw / 2 + s * 3 / 10, by, cx + rw / 2, ry, cx + rw / 2, by, body);
    t.fillRect(cx - rw / 2, ry, rw, by - ry, body);
    t.fillRect(cx - rw / 2 + g_m1(s / 10), ry + g_m1(s / 10), rw / 2 - g_m1(s / 7), by - ry - g_m1(s / 6), glass);
    t.fillRect(cx + g_m1(s / 14), ry + g_m1(s / 10), rw / 2 - g_m1(s / 7), by - ry - g_m1(s / 6), glass);
    for (int sd = -1; sd <= 1; sd += 2) {                                                     // the wheels
        const int wx = cx + sd * s * 75 / 100, wy = by + bh;
        t.fillCircle(wx, wy, s * 27 / 100, ICO_RGB(24, 24, 30)); t.fillCircle(wx, wy, g_m1(s / 9), ICO_RGB(170, 170, 180));
    }
    const int th = g_m1(s / 10), ax = cx, ay = ry - g_m1(s / 10);                              // WiFi off the roof
    for (int k = 1; k <= 3; k++) g_arc(t, ax, ay, s * k * 22 / 100, -2.4f, -0.74f, ICO_RGB(56, 232, 255), th);
    t.fillRect(ax - th, ay - th, 2 * th, 2 * th, ICO_RGB(56, 232, 255));
}
// NYANBOX: the purple box itself, drawn from a photo of one -- four bullet
// antennas on gold bases, its name round the little screen, gold buttons in a
// cross, the wrist strap, and a pink cat (this project's own, not the maker's
// logo). Under 14 it is a simpler drawing: antennas, screen, buttons, cat.
static int g_px(int v, int s) { return (v * s + (v >= 0 ? 50 : -50)) / 100; }
static void nyCat(TFT_eSPI& t, int x, int y, int w, int h, uint16_t fur, uint16_t ink) {
    const int ear = g_m1(w * 34 / 100);
    if (w < 7) {                                             // a few pixels: a block with two ears
        t.fillRect(x, y + 1, w, g_m1(h - 1), fur); t.drawPixel(x, y, fur); t.drawPixel(x + w - 1, y, fur);
        if (w > 4) { t.drawPixel(x + 1, y + 2, ink); t.drawPixel(x + w - 2, y + 2, ink); }
        return;
    }
    t.fillTriangle(x, y - ear * 6 / 10, x, y + h / 2, x + ear * 13 / 10, y + h / 8, fur);
    t.fillTriangle(x + w - 1, y - ear * 6 / 10, x + w - 1, y + h / 2, x + w - 1 - ear * 13 / 10, y + h / 8, fur);
    t.fillRoundRect(x, y, w, h, g_m1(w / 3), fur);
    const int e = g_m1(w / 7), ey = y + h * 40 / 100;
    t.fillRect(x + w * 28 / 100 - e / 2, ey, e, g_m1(e * 13 / 10), ink);
    t.fillRect(x + w * 72 / 100 - e / 2, ey, e, g_m1(e * 13 / 10), ink);
    if (w < 14) return;
    const int n = g_m1(w / 12), ny = y + h * 66 / 100, m = g_m1(w / 9), my = ny + n;
    t.fillRect(x + w / 2 - n / 2, ny, n, n, ink);            // a nose, and a smile of two little curves
    for (int sd = -1; sd <= 1; sd += 2) { t.drawLine(x + w / 2, my, x + w / 2 + sd * m / 2, my + g_m1(m / 2), ink); t.drawLine(x + w / 2 + sd * m / 2, my + g_m1(m / 2), x + w / 2 + sd * m, my, ink); }
}
static void nyWord(TFT_eSPI& t, const char* w, const uint16_t* c, int cx, int y, int z, uint16_t edge) {   // each letter its own color, outlined
    const int n = (int)strlen(w); int x = cx - (n * 6 - 1) * z / 2;
    t.setTextFont(1); t.setTextSize(z);
    for (int i = 0; i < n; i++, x += 6 * z) {
        const char ch[2] = { w[i], 0 };
        t.setTextColor(edge); for (int k = 0; k < 4; k++) { t.setCursor(x + (k == 0 ? -1 : k == 1), y + (k == 2 ? -1 : k == 3)); t.print(ch); }
        t.setTextColor(c[i]); t.setCursor(x, y); t.print(ch);
    }
    t.setTextSize(1);
}
static void icoNyan(TFT_eSPI& t, int cx, int cy, int s) {
    const uint16_t PUR = ICO_RGB(109, 73, 170), PUR_HI = ICO_RGB(182, 146, 255), PUR_LO = ICO_RGB(73, 36, 85),
                   PINK = ICO_RGB(255, 109, 170), GOLD = ICO_RGB(255, 182, 0), INK = ICO_RGB(36, 0, 85), LIT = ICO_RGB(182, 219, 255);
    const bool tiny = s < 14;
    const int W = tiny ? g_m1(g_px(130, s)) | 1 : g_px(118, s), top = cy - g_px(56, s), bot = cy + g_px(112, s), H = bot - top, x = cx - W / 2 + g_px(14, s), r = g_m1(s / 6);
    {                                                        // the strap, a loop of cord off the corner, behind everything
        const int th = g_m1(s / 9), n = 40 + 2 * s, xa = x + g_px(6, s), ya = top + g_px(10, s);
        for (int i = 0; i <= n; i++) {
            const float a = 6.2832f * i / n, k = (1 - cosf(a)) / 2;
            t.fillRect(xa - (int)(s * (0.46f * k + 0.20f * sinf(a) * sinf(a / 2))) - th / 2, ya + (int)(s * 1.28f * k), th, th, PINK);
        }
    }
    int aw = g_m1(g_px(22, s)), gap = (W - g_m1(s / 6) - 4 * aw) / 3; if (gap < 1) gap = 1;       // the antennas
    while (aw > 1 && 4 * aw + 3 * gap > W) aw--;
    const int ax = x + (W - (4 * aw + 3 * gap)) / 2, gh = g_m1(g_px(13, s)), ah = g_m1(g_px(37, s));
    for (int i = 0; i < 4; i++) {
        const int bx = ax + i * (aw + gap), by = top - gh, cw = aw >= 6 ? aw - 2 : aw, bx2 = bx + (aw - cw) / 2, tip = cw / 2;
        const uint16_t bc = aw < 4 ? ICO_RGB(146, 146, 170) : ICO_RGB(73, 73, 85);
        t.fillRect(bx, by, aw, gh + 1, GOLD); if (aw >= 4) t.fillRect(bx + aw - aw / 3, by, aw / 3, gh + 1, ICO_RGB(182, 109, 0));
        t.fillRect(bx2, by - ah + tip, cw, ah - tip, bc);
        for (int k = 0; k < tip; k++) { const int in = (int)(cw * 0.5f * (1 - sqrtf((k + 0.5f) / tip)) + 0.3f); t.fillRect(bx2 + in, by - ah + k, cw - 2 * in, 1, bc); }   // the bullet's nose
        if (cw >= 3) t.fillRect(bx2 + (cw >= 5), by - ah + tip, g_m1(cw / 5), ah - tip - (cw >= 5), ICO_RGB(182, 182, 170));
        if (cw >= 5) t.drawFastVLine(bx2 + cw - 1, by - ah + tip, ah - tip, PUR);
    }
    const int d = g_m1(s / 10);                              // the plastic: a lit edge, a shadow side, glitter
    t.fillRoundRect(x + d, top + d, W, H, r, PUR_LO);
    t.fillRoundRect(x, top, W, H, r, PUR);
    t.fillRect(x + r, top, W - 2 * r, g_m1(s / 16), PUR_HI); t.fillRect(x, top + r, g_m1(s / 16), H - 2 * r, PUR_HI);
    if (!tiny) {
        uint32_t q = 2463534242u;
        for (int i = 0, n = W * H / 26; i < n; i++) { q ^= q << 13; q ^= q >> 17; q ^= q << 5;
            t.drawPixel(x + 2 + (int)(q % (uint32_t)(W - 4)), top + 2 + (int)((q >> 12) % (uint32_t)(H - 4)), (q >> 28) < 11 ? ICO_RGB(146, 109, 255) : (q >> 28) < 14 ? PUR_LO : ICO_RGB(255, 219, 255)); }
    }
    const bool words = W >= 27;                              // the screen, with the name over and under it when there is room
    const int z = W >= 58 ? W / 29 : 1, st = g_m1(g_px(tiny ? 17 : words && z == 1 && s < 34 ? 16 : 19, s)), b = g_m1(s / 9);
    int sh = g_m1(H * (tiny ? 26 : 22) / 100), slack = 0;
    if (words) { const int room = H - 15 * z - (2 * st + b) - 8 - 2 * z; if (sh > room) sh = room; slack = (room - sh) / 4; }
    const int sw = W * (tiny ? 64 : 62) / 100, sx = x + (W - sw) / 2, ny = top + 2 + slack, sy = words ? ny + 8 * z + 1 + slack : top + H * (tiny ? 14 : 18) / 100;
    if (!tiny) t.drawRect(sx - 1, sy - 1, sw + 2, sh + 2, PUR_LO);
    t.fillRect(sx, sy, sw, sh, ICO_RGB(0, 0, 0));
    if (sh >= 9) {
        const int lh = g_m1(sh / 10) + (sh > 14), step = (sh - 2) / 3;
        for (int i = 0; i < 3; i++) t.fillRect(sx + sw * 24 / 100, sy + 2 + i * step, sw * (i == 0 ? 34 : i == 1 ? 46 : 28) / 100, lh, LIT);
        t.fillRect(sx + sw * 10 / 100, sy + 2, g_m1(sw * 7 / 100), lh, GOLD);
        t.fillRect(sx + sw - 2 - (sw > 30), sy + 2, 1 + (sw > 30), sh / 2, LIT);
    } else if (sh >= 3) { t.fillRect(sx + 1, sy + 1, sw / 2, 1, LIT); if (sh >= 5) t.fillRect(sx + 1, sy + 3, sw * 2 / 3, 1, LIT); }
    const uint16_t c1[4] = { PINK, PINK, PINK, PINK }, c2[3] = { ICO_RGB(109, 219, 255), ICO_RGB(255, 219, 255), ICO_RGB(73, 109, 255) };
    if (words) {
        const int by = sy + sh + 2 + slack;
        nyWord(t, "Nyan", c1, x + W / 2, ny, z, INK);
        nyWord(t, "BOX", c2, x + W / 2 - (W > 40 ? 2 * z : 0), by, z, INK);
        if (W > 40) {                                        // the star on the n, and the bolt after the X
            const uint16_t YEL = ICO_RGB(255, 255, 0); const int gx = x + W / 2 + 12 * z, gy = ny + z / 2, qx = x + W / 2 + 9 * z;
            t.fillRect(gx - z, gy, 3 * z, z, YEL); t.fillRect(gx, gy - z, z, 3 * z, YEL);
            t.fillTriangle(qx + 3 * z, by, qx, by + 4 * z, qx + 2 * z, by + 4 * z, YEL); t.fillTriangle(qx + 4 * z, by + 3 * z, qx + z, by + 3 * z, qx + z, by + 7 * z, YEL);
        }
    } else if (!tiny) {                                      // too small for letters: their colors
        t.fillRect(sx, top + H * 7 / 100, sw, g_m1(H * 7 / 100), PINK);
        const int bw = g_m1(sw / 3);
        for (int i = 0; i < 3; i++) t.fillRect(sx + i * bw, sy + sh + g_m1(H * 4 / 100), g_m1(bw - (bw > 3)), g_m1(H * 8 / 100), c2[i]);
    }
    const int kx = x + W * (tiny ? 26 : 28) / 100, ky = words ? sy + sh + 2 + 2 * slack + 7 * z + 2 + st : top + H * (tiny ? 70 : 72) / 100;
    static const int8_t D[5][2] = { { 0, 0 }, { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };        // gold buttons in a cross
    for (int i = 0; i < 5; i++) {
        const int px = kx + D[i][0] * st, py = ky + D[i][1] * st;
        if (b >= 3) { t.fillCircle(px + 1, py + 1, b / 2, PUR_LO); t.fillCircle(px, py, b / 2, GOLD); } else t.fillRect(px, py, b, b, GOLD);
    }
    const int cw = g_m1(W * (tiny ? 46 : 44) / 100), ch = g_m1(cw * (tiny ? 92 : 78) / 100), kcx = x + W - cw - g_m1(W * 5 / 100) + g_m1(W / 16), kcy = bot - ch - g_m1(H * 7 / 100);
    if (cw >= 7) for (int k = 0; k < 4; k++) nyCat(t, kcx + (k == 0 ? -1 : k == 1), kcy + (k == 2 ? -1 : k == 3), cw, ch, INK, INK);
    nyCat(t, kcx, kcy, cw, ch, PINK, INK);
}
// Which of these a catch is, from its title; 0 when it is none of them.
uint8_t gadgetOf(const char* title) {
    if (!title) return 0;
    if (!strncmp(title, "PWNAGOTCHI", 10)) return 1;
    if (!strncmp(title, "PINEAPPLE", 9) || !strncmp(title, "HAK5", 4) || !strncmp(title, "KARMA", 5)) return 2;
    if (!strncmp(title, "DEAUTHER", 8)) return 3;
    if (!strncmp(title, "WARDRIVER", 9) || !strncmp(title, "BISCUIT", 7)) return 4;
    if (!strncmp(title, "NYANBOX", 7)) return 5;
    return 0;
}
void drawGadgetIcon(TFT_eSPI& t, uint8_t gadget, int cx, int cy, int s) {
    switch (gadget) {
    case 1: icoPwnagotchi(t, cx, cy, s); break;
    case 2: icoPineapple(t, cx, cy, s); break;
    case 3: icoDeauther(t, cx, cy, s); break;
    case 4: icoWardriver(t, cx, cy, s); break;
    case 5: icoNyan(t, cx, cy, s); break;
    default: break;
    }
}
