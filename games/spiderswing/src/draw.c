/* Spider Swing: greenhouse, web threads and independent split-screen cameras.
 * MIT, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * Widescreen (DESIGN.md "Widescreen"): a vertical climb. A screen wider than 320 centres the 320-px stage
 * (rs_screen_origin in draw_init); each view keeps its "base" area (the full screen: 320 x 240; a pane: the width
 * it has at 320) with the same camera, zoom and clamps, centred in it, and shows more of the garden on both sides:
 * the far lianas (a 1024-px panorama: no repeat), the course's vines and, further out, more vines of the garden.
 * The game and its camera never look at the width. */
#include "game.h"
#include "assets.h"
#include "sine.h"
#include "house_ui.h"
#include "game_text.h"
#include "house_tall.h"             /* a phone held upright: the title and the panels in the columns shown */
static ht_title_out title_out;            /* where the narrow title put its glyph and slots (drawn every title frame) */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef struct view { int cx,cy,mx,my; rs_color sky[240]; } view;
static view V[4];
static rs_viewport VP[4];
static int nviews,shown_state=-1,shown_best=-1;
/* web(): the foreground layer's pixels (per frame): the widest screen's, or a tall screen's (320 columns) */
#define WEB_PX (RS_SCREEN_W_MAX*RS_SCREEN_H>RS_SCREEN_W*RS_SCREEN_H_MAX?RS_SCREEN_W_MAX*RS_SCREEN_H:RS_SCREEN_W*RS_SCREEN_H_MAX)
static uint8_t web_px[WEB_PX];
static int wide(void) { return rs_screen_width()>RS_SCREEN_W; }
static int map_w(void) { return wide()?128:64; }
/* a tall screen (DESIGN.md "Tall screen"): the views as tall as the screen (rs_viewport_layout), the maps 64 rows */
static int tall(void) { return rs_screen_height()>RS_SCREEN_H; }
static int map_h(void) { return tall()?64:32; }
static int full(const rs_viewport *vp) { return vp->w==rs_screen_width() && vp->h==rs_screen_height(); }
/* a zoomed tall screen: the HUD (BG1's top HUD_LINES: the score's and the hint's rows) pinned at screen line
 * HUD_PIN_Y while one spider climbs */
#define HUD_PIN_Y 14
#define HUD_LINES 64
/* a view's base area: its width at 320 columns (the full screen: 320; a pane: its width at 320) and the view x of
 * its left edge (centred in the view). At 320: the whole view. A zoomed tall screen's full view: the columns shown
 * (the camera keeps the climb in them). */
static int base_w(const rs_viewport *vp) {
 if(tall() && full(vp)) return rs_screen_visible_x1()-rs_screen_visible_x0();
 if(!wide()) return vp->w;
 if(vp->h==RS_SCREEN_H && vp->w==rs_screen_width()) return RS_SCREEN_W;
 return vp->w*2>rs_screen_width()?RS_SCREEN_W:(RS_SCREEN_W-RS_VIEW_DIVIDER)/2;
}
static int base_x(const rs_viewport *vp) {
 if(tall() && full(vp)) return rs_screen_visible_x0()-rs_screen_origin_x()-vp->x;
 return (vp->w-base_w(vp))/2;
}
/* the full-screen view draws its sprites without viewports (stage coordinates): view x + vp->x, view y + vp->y */
static int stage_dx(const rs_viewport *vp) { return full(vp)?vp->x:0; }
static int stage_dy(const rs_viewport *vp) { return full(vp)?vp->y:0; }
/* 1 when s is plain ASCII (no accent above a letter, no 16x16 glyph: it needs no free row above it) */
static int ascii(const char *s) { for(;*s;s++) if((unsigned char)*s>=0x80) return 0; return 1; }
#define SKY_TOP RS_HEX(0x80bbaa)    /* the greenhouse's sky, top to bottom (the raster) */
#define SKY_BOTTOM RS_HEX(0xf2e8bb)
static const rs_color title_ramps[2][3]={
 {RS_RGB8(237,194,255),RS_RGB8(182,122,226),RS_RGB8(115,63,158)},
 {RS_RGB8(255,234,153),RS_RGB8(232,182,93),RS_RGB8(155,100,64)}};
static void raster(int line,void *user) {
 (void)user; int p=rs_viewport_current(); if(p<0 || p>=nviews) p=0;
 int y=line-VP[p].y; if(y>=0 && y<240) rs_pal_set(0,V[p].sky[y]);
 else if(y>=240 && y<VP[p].h) rs_pal_set(0,hu_lerp_color(SKY_TOP,SKY_BOTTOM,y*256/VP[p].h));   /* a tall view */
}
/* the three layers' maps: 128 columns on a wide screen (more than 64 tiles across), 64 at 320; 64 rows on a tall one */
static void maps_setup(void) {
 int mh=map_h();
 rs_bg_setup(RS_BG1,map_w(),mh,VR_BG1);rs_bg_setup(RS_BG2,map_w(),mh,VR_BG2);rs_bg_setup(RS_BG3,map_w(),mh,VR_BG3);
}
/* the far lianas' tiles; widescreen: the wide panorama's follow the classic ones (a 320 screen loads only those) */
static void hills_load(void) {
 int hills=wide()?gm_bg3_wide_tile_count:gm_bg3_tile_count;
 uint8_t blank[64]={0};
 rs_tiles_load(VR_BG3,gm_bg3_tiles,hills);rs_tiles_load8(VR_BG3+hills,blank,1);
}
/* after a state was loaded (main.c state_loaded): one saved at another width brings that width's maps and tiles;
 * set up this width's (every layer is drawn again on the next frame) */
void draw_relayout(void) {
 if(rs_bg_map_w(RS_BG3)==map_w() && rs_bg_map_h(RS_BG3)==map_h()) return;
 maps_setup();hills_load();
}
void draw_init(void) {
 rs_screen_origin(rs_screen_margin());       /* widescreen: the 320-px stage centred, the garden wider */
 hu_config cfg=hu_defaults();cfg.obj_tile=KIT_OBJ_TILE;cfg.obj_vram=VR_OBJ;cfg.obj_pal=3;hu_init(&cfg);
 maps_setup();
 hills_load();
 uint8_t blank[64]={0};rs_tiles_load8(VR_BG2,blank,1);
 rs_pal_load(RS_PAL_BG(PAL_HILLS),gm_hills_pal,16);
 static const rs_color greens[9]={0,RS_HEX(0x345951),RS_HEX(0xfff6dc),RS_HEX(0x4d8064),RS_HEX(0xc3dc98),RS_HEX(0x83b475),RS_HEX(0xdde9b0),RS_HEX(0xa9c8af),RS_HEX(0xd4edf0)};
 rs_pal_load(RS_PAL_BG(PAL_GROUND),greens,9);
 rs_obj_base(VR_OBJ);rs_tiles_load(VR_OBJ,gm_obj_tiles,gm_obj_tile_count);
 rs_pal_load(RS_PAL_OBJ(0),gm_obj_pals,48);rs_pal_load(RS_PAL_OBJ(4),gm_obj_pals+64,32);
 rs_pal_load(RS_PAL_OBJ(6),gm_flower_pals,32);
 for(int l=0;l<3;l++) rs_bg_enable(l,1);
 memset(V,0,sizeof V);memset(VP,0,sizeof VP);nviews=0;
 rs_raster(raster,NULL);
}
static int floor8(int y) { return y>=0?y/8:(y-7)/8; }
static int ppal(int p) { return p?hu_player_pal(p):0; }
static int zoom_x(const rs_viewport *vp) { return base_w(vp)<240?128:256; }
static int zoom_y(const rs_viewport *vp) { return vp->h<200?128:256; }
static int sx(const view *v,const rs_viewport *vp,int x) { return (x-v->cx)*zoom_x(vp)/256+base_x(vp); }
static int sy(const view *v,const rs_viewport *vp,int y) { return (y-v->cy)*zoom_y(vp)/256; }
static void spr(int id,int x,int y,int prio,int pal,const rs_viewport *vp) {
 const gm_sprite_def *s=&gm_spr[id];
 if(x<=-(int)s->w || x>=vp->w || y<=-(int)s->h || y>=vp->h) return;
 rs_spr(x+stage_dx(vp),y+stage_dy(vp),s->tile,s->w,s->h,pal<0?s->pal:pal,prio,0);
}
static int hero_frame(const hero *h,int t) {
 if(h->state==HS_HIT || h->state==HS_DOWN) return SPR_HERO_HIT;
 if(h->land_t<5) return SPR_HERO_SQUASH;
 if(h->mode==MODE_FLY) return h->vy<0?SPR_HERO_STRETCH:SPR_HERO_AIR;
 return SPR_HERO_IDLE+(t/8)%2;
}
static void blossom(const world *w,int anchor,int frame,int x,int y,int small,const rs_viewport *vp){
 static const int normal[FLOWER_TYPES]={SPR_FLOWER,SPR_FLOWER_BELL,SPR_FLOWER_STAR,SPR_FLOWER_ROSETTE,SPR_FLOWER_ORCHID};
 static const int compact[FLOWER_TYPES]={SPR_FLOWER_SMALL,SPR_FLOWER_BELL_SMALL,SPR_FLOWER_STAR_SMALL,SPR_FLOWER_ROSETTE_SMALL,SPR_FLOWER_ORCHID_SMALL};
 int kind=flower_kind(w,anchor),color=flower_color(w,anchor),size=small?16:24;
 spr((small?compact[kind]:normal[kind])+frame,x-size/2,y-size/2,1,color?5+color:2,vp);
}
static void background(const view *v,rs_viewport *vp) {
 int xoff=v->cx*zoom_x(vp)/256-base_x(vp),yoff=v->cy*zoom_y(vp)/256,fx=floor8(xoff),fy=floor8(yoff);
 int dx=xoff-fx*8,dy=yoff-fy*8;
 int cols=(vp->w+dx+7)/8,rows=(vp->h+dy+7)/8;
 for(int r=0;r<rows;r++) for(int c=0;c<cols;c++) {
  int yy=(fy+r)%HILLS_H;if(yy<0) yy+=HILLS_H;
  rs_bg_put(RS_BG3,v->mx+c,v->my+r,wide()?gm_hills_wide_map[yy*128+((fx+c)&127)]:gm_hills_map[yy*64+((fx+c)&63)]);
 }
 vp->sx[2]=(int16_t)(v->mx*8+dx);vp->sy[2]=(int16_t)(v->my*8+dy);
}
static void pixel(uint8_t *p,int x,int y,int color,const rs_viewport *vp) {
 if(x>=0 && x<vp->w && y>=0 && y<vp->h) p[y*vp->w+x]=(uint8_t)color;
}
static void stroke(uint8_t *p,int ax,int ay,int bx,int by,int color,int width,const rs_viewport *vp){
 int dx=abs(bx-ax),xx=ax<bx?1:-1,dy=-abs(by-ay),yy=ay<by?1:-1,err=dx+dy;
 for(int k=0;k<1000;k++){
  for(int i=-width;i<=width;i++)pixel(p,ax+i,ay,color,vp);
  if(ax==bx && ay==by)break;
  int e=err*2;if(e>=dy){err+=dy;ax+=xx;}if(e<=dx){err+=dx;ay+=yy;}
 }
}
static void webline(uint8_t *p,int ax,int ay,int bx,int by,const rs_viewport *vp){stroke(p,ax+1,ay+1,bx+1,by+1,1,0,vp);stroke(p,ax,ay,bx,by,2,0,vp);}
static void leaf(uint8_t *pixels,int x,int y,int side,int scale,const rs_viewport *vp){
 int length=scale?7:12,height=scale?3:5;
 for(int t=0;t<length;t++){int thick=height*(length-t)*t*4/(length*length);int xx=x+side*t,yy=y-t/2;
  for(int k=-thick;k<=thick;k++)pixel(pixels,xx,yy+k,k<0?4:3,vp);
  pixel(pixels,xx,yy,5,vp);
 }
}
static void branch(uint8_t *pixels,int ax,int ay,int bx,int by,int small,const rs_viewport *vp){
 int px=ax,py=ay,side=bx>ax?1:-1;
 for(int k=1;k<=32;k++){int inv=32-k,x=(inv*inv*ax+2*inv*k*(ax+side*12)+k*k*bx)/1024,y=(inv*inv*ay+2*inv*k*(by-25)+k*k*by)/1024;
  stroke(pixels,px+1,py+1,x+1,y+1,1,small?0:1,vp);stroke(pixels,px,py,x,y,5,small?0:1,vp);stroke(pixels,px-1,py,x-1,y,4,0,vp);
  if(k==12 || k==23){leaf(pixels,x,y,-side,small,vp);leaf(pixels,x,y+3,side,small,vp);}px=x;py=y;
 }
}
/* a leafy vine down the whole view, through world x x0 (+-7 px, the sine's phase), a pair of leaves every 40 px
 * (dir: the side of the upper leaf) */
static void vine(uint8_t *pixels,const view *v,const rs_viewport *vp,int x0,int phase,int dir,int small){
 int previous_x=0,previous_y=0;
 int top=floor8(v->cy-48)*8,bottom=v->cy+vp->h*256/zoom_y(vp)+48;
 for(int yy=top;yy<=bottom;yy+=4){int xx=x0+ss_sine[(yy+phase)&255]*7/32768,x=sx(v,vp,xx),y=sy(v,vp,yy);
  if(yy!=top){stroke(pixels,previous_x+1,previous_y,x+1,y,1,small?1:2,vp);stroke(pixels,previous_x,previous_y,x,y,5,small?0:1,vp);stroke(pixels,previous_x-1,previous_y,x-1,y,4,0,vp);}
  if(yy%40==0){leaf(pixels,x,y,dir,small,vp);leaf(pixels,x,y+5,-dir,small,vp);}
  previous_x=x;previous_y=y;
 }
}
/* widescreen: more vines of the garden outside the course's two, every 128 px, where the view shows them */
static void outer_vines(uint8_t *pixels,const view *v,const rs_viewport *vp,int small){
 for(int k=1;k<=3;k++)for(int side=0;side<2;side++){
  int x0=side?294+k*128:26-k*128,x=sx(v,vp,x0);
  if(x<-24 || x>=vp->w+24) continue;
  vine(pixels,v,vp,x0,side*91+k*57,(k+side)%2?-1:1,small);
 }
}
static void web(const world *w,int player,const view *v,const rs_viewport *vp,int *next,int state){
 uint8_t *pixels=web_px;const hero *h=&w->h[player];int small=vp->h<200;
 memset(pixels,0,(size_t)vp->w*(size_t)vp->h);
 if(state==ST_TITLE || state==ST_OVER){
  int bx=base_x(vp);
  if(wide()){       /* the branches hang from two vines (in the margins) */
   view still;still.cx=still.cy=0;
   vine(pixels,&still,vp,-14,196,1,0);vine(pixels,&still,vp,334,68,-1,0);
  }
  int oy=-stage_dy(vp)+(state==ST_TITLE && ht_narrow()?TITLE_TALL_DY:0);   /* (a tall screen: the stage's lines lower in the
                                                    * view; zoomed: the title's flowers lower) */
  branch(pixels,bx-14,60+oy,bx+89,102+oy,0,vp);branch(pixels,bx+334,60+oy,bx+231,102+oy,0,vp);
 }else{
  /* The foreground stems share the flowers' world coordinates, so their connections never slide apart. */
  for(int side=0;side<2;side++) vine(pixels,v,vp,side?294:26,side*91,side?-1:1,small);
  if(wide()) outer_vines(pixels,v,vp,small);
  for(int id=h->anchor-2;id<=h->anchor+6;id++)if(id>=0){int ax,ay;anchor_pos(w,id,&ax,&ay);int side=ax<160?0:1,stem_y=ay-52,stem_x=(side?294:26)+ss_sine[(stem_y+side*91)&255]*7/32768;
   branch(pixels,sx(v,vp,stem_x),sy(v,vp,stem_y),sx(v,vp,ax),sy(v,vp,ay)-(small?7:11),small,vp);
  }
 }
 if(h->state==HS_RUN){int ax,ay;anchor_pos(w,h->anchor,&ax,&ay);int x=sx(v,vp,(int)(h->wx/Q16_ONE)),y=sy(v,vp,h->y/Q16_ONE);
  if(h->mode==MODE_SWING || h->mode==MODE_CATCH)webline(pixels,sx(v,vp,ax),sy(v,vp,ay),x,y,vp);
  else {int bx,by,tx,ty;silk_segment(h,&bx,&by,&tx,&ty);webline(pixels,sx(v,vp,tx),sy(v,vp,ty),x,y,vp);}
  if(h->mode==MODE_FLY)for(int k=1;k<=3;k++){int xx=x-h->vx*k*3/Q16_ONE*zoom_x(vp)/256,yy=y-h->vy*k*3/Q16_ONE*zoom_y(vp)/256;pixel(pixels,xx,yy,8,vp);}
 }
 int cols=(vp->w+7)/8,rows=(vp->h+7)/8;
 for(int r=0;r<rows;r++)for(int c=0;c<cols;c++){
  uint8_t tile[64];int ink=0;
  for(int y=0;y<8;y++)for(int x=0;x<8;x++){int xx=c*8+x,yy=r*8+y;tile[y*8+x]=(uint8_t)(xx<vp->w && yy<vp->h?pixels[yy*vp->w+xx]:0);ink|=tile[y*8+x];}
  int id=0;if(ink && *next<1024){   /* the layer's 1023 tiles (a guard: the views never need that many) */id=(*next)++;rs_tiles_load8(VR_BG2+id,tile,1);}rs_bg_put(RS_BG2,v->mx+c,v->my+r,RS_MAP(id,PAL_GROUND,0,0,0));
 }
}
static void scene(const world *w,int p,int t,const view *v,const rs_viewport *vp){
 const hero *h=&w->h[p];int small=vp->h<200,size=small?16:32,x=sx(v,vp,(int)(h->wx/Q16_ONE)),y=sy(v,vp,h->y/Q16_ONE);
 spr(small?SPR_HERO_ICON:hero_frame(h,t),x-size/2,y-size/2,2,ppal(p),vp);
 if(h->smooth_t>0){int ax,ay;anchor_pos(w,h->anchor,&ax,&ay);hu_sparkle(sx(v,vp,ax)-4+stage_dx(vp),sy(v,vp,ay)-4+stage_dy(vp),w->t,2);}
 for(int a=h->anchor-2;a<=h->anchor+6;a++)if(a>=0){
  int ax,ay;anchor_pos(w,a,&ax,&ay);int frame=a==h->anchor && h->wait>flower_life(a)*2/3;
  int fs=small?16:24;
  blossom(w,a,frame,sx(v,vp,ax),sy(v,vp,ay),small,vp);
  if(a==h->anchor+1)hu_sparkle(sx(v,vp,ax)+fs/2+2+stage_dx(vp),sy(v,vp,ay)-fs/2+stage_dy(vp),w->t,2);
  if(a>=h->anchor && h->apple_id<a){dew_pos(w,a,&ax,&ay);spr(SPR_DEW,sx(v,vp,ax)-4,sy(v,vp,ay)-4+hu_bob(w->t+a,80,1),1,-1,vp);}
  if(a>=12 && a%5==3){bee_pos(w,a,w->t,&ax,&ay);spr((small?SPR_BEE_SMALL:SPR_BEE)+(w->t/5)%2,sx(v,vp,ax)-(small?8:12),sy(v,vp,ay)-(small?4:8),2,-1,vp);}
 }
}
/* a HUD line centred at row y: on two rows (split at the space nearest its middle) when it is wider than cols
 * columns (a zoomed tall screen's columns shown). Returns the rows taken. */
static int hud_line(const char *s,int y,int cols) {
 int n=(int)strlen(s),cut=-1;
 if(hu_width(s,0)>cols) for(int i=0;i<n;i++) if(s[i]==' ' && (cut<0 || abs(i-n/2)<abs(cut-n/2))) cut=i;
 if(cut<0) {hu_text(hu_center(s,0),y,s);return 1;}
 char a[128];snprintf(a,sizeof a,"%.*s",cut,s);
 hu_text(hu_center(a,0),y,a);hu_text(hu_center(s+cut+1,0),y+1,s+cut+1);return 2;
}
static void icon(int p,int cx,int cy,int t,void *user) {
 (void)user;rs_viewport vp={0};vp.w=320;vp.h=240;
 spr(SPR_HERO_ICON,cx-8,cy-8+hu_bob(t+p*16,64,1),2,ppal(p),&vp);
}
static void ranking(const world *w,hu_standing *rank) {
 int scores[4];for(int p=0;p<w->players;p++) scores[p]=w->h[p].score;
 hu_rank(rank,w->players,scores,scores);
}
void draw_frame(const world *w,int state,int st_t,int best,int new_best,int paused) {
 int multi=w->players>1 && (state==ST_PLAY || state==ST_DEAD);
 int fresh=nviews!=(multi?w->players:1) || shown_state==ST_TITLE;
 nviews=rs_viewport_layout(multi?w->players:1,0,VP);
 /* a zoomed tall screen (DESIGN.md "Tall screen"): one spider climbing fills the display's height, the sides cropped
  * (its camera keeps the climb in the columns shown: base_w), the HUD pinned at the screen's top; the title and the
  * panels the same view (laid out in the columns shown: house_tall.h); only the split screens (2-4 spiders, a view each
  * across the stage) show every column (rs_screen_fill(0)) */
 int hud=tall() && !multi && (state==ST_PLAY || state==ST_DEAD);
 rs_screen_fill(!multi);
 rs_bg_pin(RS_BG1,0,hud?HUD_LINES:0,HUD_PIN_Y);
 int ui_pin=!ht_narrow() || multi?HT_PIN_OFF:state==ST_TITLE?HT_PIN_TITLE:state==ST_OVER?HT_PIN_PANEL:HT_PIN_OFF;
 if(ui_pin) ht_pin(ui_pin);   /* the title and the panels at the same place on every game's screen (BG1: 64 rows) */
 hu_clear();rs_oam_clear();rs_brightness(paused?9:15);
 int next=1;
 for(int p=0;p<nviews;p++) {
  view *v=&V[p];rs_viewport *vp=&VP[p];const hero *h=&w->h[p];
  /* the right-hand views' scene layers from map column 32 (widescreen: 64, the views are wider) */
  int right=vp->x>rs_screen_left(),bw=base_w(vp);
  v->mx=right?(wide()?64:32):0;v->my=vp->y>rs_screen_top()?(tall()?32:16):0;
  int ax,ay;anchor_pos(w,h->anchor+1,&ax,&ay);
  /* the camera: in the view's base area (at 320: the view), the same at every width */
  int cx=((int)(h->wx>>16)+ax)/2-bw*256/zoom_x(vp)/2;
  int cy=((h->y>>16)+ay)/2-vp->h*256/zoom_y(vp)*55/100;
  if(state==ST_TITLE || state==ST_OVER) cx=cy=0;
  if(fresh) {v->cx=cx;v->cy=cy;}
  else if(!paused) {v->cx+=(cx-v->cx)/10;v->cy+=(cy-v->cy)/10;}
  if((state==ST_PLAY || state==ST_DEAD) && !paused) {
   int x=sx(v,vp,(int)(h->wx>>16))-base_x(vp),y=sy(v,vp,h->y>>16),top=multi?52:hud?72+HUD_PIN_Y:72;
   if(x<20) v->cx=(int)(h->wx>>16)-20*256/zoom_x(vp);
   if(x>bw-20) v->cx=(int)(h->wx>>16)-(bw-20)*256/zoom_x(vp);
   if(y<top) v->cy=(h->y>>16)-top*256/zoom_y(vp);
   if(y>vp->h-20) v->cy=(h->y>>16)-(vp->h-20)*256/zoom_y(vp);
  }
  for(int y=0;y<vp->h && y<RS_SCREEN_H;y++) {     /* (a tall view: the raster carries the gradient on) */
   rs_color top=SKY_TOP,bottom=SKY_BOTTOM;
   v->sky[y]=hu_lerp_color(top,bottom,y*256/vp->h);
  }
  background(v,vp);web(w,p,v,vp,&next,state);
  /* the UI layer: the right-hand views on map columns 20..39 (the kit's UI area, its text checks); the scene layers
   * keep column 32 (the hills write a 21st column while scrolling). Widescreen: the panel keeps its 320 size,
   * centred in the wider view (the layer scrolled by -base_x); the right-hand views' panels start past what the
   * left-hand views show, so that no view shows its neighbour's (and stay on the kit's UI area of the screen). */
  int bx=base_x(vp),ux=right?(RS_SCREEN_W/2+bx+7)/8:hud?bx/8:0;
  int prow=full(vp)?floor8(vp->y+vp->h/2):v->my+vp->h/16;   /* PAUSED: the view's middle row */
  vp->sx[0]=(int16_t)(ux*8-bx);vp->sx[1]=(int16_t)(v->mx*8);vp->sy[0]=vp->sy[1]=(int16_t)(v->my*8);
  vp->layers=7;vp->objs=1;
  hu_view_oam_begin(vp);
  if(state==ST_PLAY || state==ST_DEAD) {
   scene(w,p,st_t,v,vp);
   if(!multi) hu_number(h->score,base_x(vp)+bw/2+stage_dx(vp),8+(hud?rs_screen_top()+HUD_PIN_Y:0),3);
   char text[128];int left=flower_life(h->anchor)-h->wait;if(left<0)left=0;
   if(multi) {
    /* the panel: the score line and the state line; a line whose texts have accents or tall glyphs (they take
     * the row above) gets a free row above it, the panel grows */
    int y=v->my+1,y1,y2;
    if(!ascii(TR(SPLIT_SCORE))) y++;
    y1=y++;
    if(!ascii(TR(SPLIT_OUT)) || !ascii(TR(SPLIT_FLY)) || !ascii(TR(MSG_CAUGHT)) || !ascii(TR(SPLIT_RELEASE))) y++;
    y2=y++;
    hu_panel(ux,v->my,(bw+7)/8,y-v->my+1);
    rs_strf(text,sizeof text,TR(SPLIT_SCORE),p+1,h->score,h->apples);hu_box_text(ux+1,y1,text);
    if(h->state!=HS_RUN) rs_strf(text,sizeof text,"%s",TR(SPLIT_OUT));
    else if(h->mode==MODE_FLY) rs_strf(text,sizeof text,"%s",TR(SPLIT_FLY));
    else if(h->mode==MODE_CATCH) rs_strf(text,sizeof text,"%s",TR(MSG_CAUGHT));
    else rs_strf(text,sizeof text,TR(SPLIT_RELEASE),(left+59)/60);
    hu_box_text(ux+1,y2,text);
   } else {
    rs_strf(text,sizeof text,"%s",h->mode==MODE_FLY?TR(MSG_STEER):h->mode==MODE_CATCH?TR(MSG_CAUGHT):TR(MSG_RELEASE));
    /* (a zoomed tall screen: in the columns shown, a line wider than them on two rows) */
    int cols=hud?RS_SCREEN_W/8-2*((base_x(vp)+stage_dx(vp)+7)/8):1000;
    int rows=hud_line(text,4,cols);
    rs_strf(text,sizeof text,TR(HUD_DEW_FLOWER),h->apples,(left+59)/60);hud_line(text,4+rows+1,cols);
   }
   if(paused) {   /* 2x, or 1x when 2x is wider than the view */
    const char *s=HTR(PAUSED);int cols=bw/8;
    if(hu_width(s,1)<=cols) hu_big(ux+(cols-hu_width(s,1))/2,prow,s,HU_BIG_FREE);
    else hu_text(ux+(cols-hu_width(s,0))/2,prow+1,s);
   }
  }
  hu_view_oam_end(vp);
 }
 if(!multi) {
  /* the title's and the results' sprites: in stage coordinates, on the 320-px stage */
  rs_viewport stage={0};stage.w=RS_SCREEN_W;stage.h=RS_SCREEN_H;
  rs_viewport *vp=&stage;hu_standing rank;ranking(w,&rank);
  int slide=state==ST_OVER?hu_slide_in(st_t,20,200):0;
  if(state==ST_TITLE) {
   /* (a zoomed tall screen: the house title in the columns shown, house_tall.h, its standard rows: the hint above the
    * prompt; the spider and its flowers between the slots and the text under them: ht_title_out gap_y0..1) */
   int tz=ht_narrow();ht_title tc={TR(VERB),MAX_PLAYERS,HT_ROW_SLOTS,0,TR(HINT)};
   if(tz) {ht_logo("SPIDER SWING",title_ramps,2,HT_ROW_LOGO,0);ht_title_draw(&tc,st_t,best,&title_out);}
   else {hu_logo("SPIDER SWING",title_ramps,2,2,0);hu_title_draw(st_t,best);hu_text(hu_center(TR(HINT),0),16,TR(HINT));}
   if(tz) ht_title_sprites(&tc,&title_out,st_t,icon,NULL);else hu_title_sprites(st_t,icon,NULL);
   int sy=tz?(title_out.gap_y0+title_out.gap_y1)/2-16:92;
   spr(SPR_HERO_IDLE+(st_t/24)%2,144,sy+hu_bob(st_t,64,4),2,0,vp);
   blossom(w,0,0,89,sy+21,0,vp);blossom(w,1,0,231,sy+21,0,vp);
  }
  if(state==ST_OVER) {
   if(w->players==1) {
    static const int medals[4]=MEDAL_SCORES;
    if(ht_narrow()) {   /* a phone held upright: the panel in the columns shown */
     ht_banner(4,HTR(GAME_OVER));ht_gameover_panel(new_best,NULL,HTR(BACK_TITLE));
     ht_gameover_sprites(w->h[0].score,best,hu_medal_of(w->h[0].score,medals),st_t,slide);
     ht_retry_line_at(ht_gameover_retry_row(NULL),st_t,RETRY_LOCK,HTR(BACK_TITLE));
    } else {
     hu_banner(4,HTR(GAME_OVER));hu_gameover_panel(1,new_best,w->h[0].score,0);
     hu_gameover_sprites(1,w->h[0].score,0,best,hu_medal_of(w->h[0].score,medals),st_t,slide);
     hu_retry_line(st_t,RETRY_LOCK,HTR(BACK_TITLE));
    }
   } else {
    int tz=ht_narrow();
    if(tz) {ht_results_panel(&rank,NULL);ht_results_sprites(&rank,st_t,slide);}
    else {hu_results_panel(&rank,NULL);hu_results_sprites(&rank,st_t,slide);}
    for(int i=0;i<rank.n;i++) {int x,y;if(tz) ht_results_icon_pos(&rank,i,&x,&y);else hu_results_icon_pos(&rank,i,&x,&y);spr(SPR_HERO_ICON,x-8,y-8+slide,3,ppal(rank.order[i]),vp);}
    if(tz) ht_retry_line_at(hu_results_retry_row(&rank),st_t,RETRY_LOCK,HTR(BACK_TITLE));
    else hu_retry_line_at(hu_results_retry_row(&rank),st_t,RETRY_LOCK,HTR(BACK_TITLE));
   }
  }
  /* the full view's layers start at its left edge (stage x VP[0].x: -margin on a wide screen) */
  rs_bg_scroll(RS_BG1,0,-slide);rs_bg_scroll(RS_BG2,-VP[0].x,-VP[0].y);
  if(ui_pin && slide) rs_bg_pin(RS_BG1,0,RS_SCREEN_H+slide,ht_pin_screen_y(ui_pin));   /* (the sliding panel shows once) */
  rs_bg_scroll(RS_BG3,VP[0].sx[2]-VP[0].x,VP[0].sy[2]-VP[0].y);    /* (a tall screen: the view from its top) */
  rs_viewports(0,NULL,0);
 } else rs_viewports(nviews,VP,RS_HEX(0x284d42));
 shown_state=state;shown_best=best;
}
#define S(v) rs_state_var("draw." #v,&(v),sizeof(v))
void draw_state(void) { S(V);S(VP);S(nviews);S(shown_state);S(shown_best);RS_STATE_RASTER(raster); }
#undef S
