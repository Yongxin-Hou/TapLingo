// Geometry shared by the Accessibility and Vision readers. All input to
// these helpers is in global screen points, using a top-left origin.
#pragma once
#include <math.h>
#include <stddef.h>
#include <stdbool.h>
typedef struct { double x,y,w,h; } TLBox;
static inline bool tlUsable(TLBox b){
    return b.w>0&&b.h>0&&isfinite(b.x)&&isfinite(b.y)&&isfinite(b.w)&&isfinite(b.h);
}
static inline bool tlHit(TLBox b,double x,double y,double dx,double dy){
    return tlUsable(b)&&x>=b.x-dx&&x<=b.x+b.w+dx&&y>=b.y-dy&&y<=b.y+b.h+dy;
}
static inline bool tlSelection(bool manual,TLBox bounds,double x,double y,bool sameLeaf){
    if(manual)return true;
    if(tlUsable(bounds))return tlHit(bounds,x,y,3.0,4.0);
    // No selected range bounds. Only trust the actual hit text node,
    // never a stale selection from another view or a whole web area.
    return sameLeaf;
}
static inline TLBox tlFromVision(TLBox clip,TLBox unit){
    return (TLBox){clip.x+unit.x*clip.w,clip.y+(1-unit.y-unit.h)*clip.h,
                   unit.w*clip.w,unit.h*clip.h};
}
static inline double tlDistance(TLBox box,double x,double y){
    if(!tlHit(box,x,y,4,6))return INFINITY;
    double dx=fmax(0,fabs(x-box.x-box.w/2)-box.w/2);
    double dy=fmax(0,fabs(y-box.y-box.h/2)-box.h/2);
    return dx*5+dy*5+fabs(y-box.y-box.h/2)+fabs(x-box.x-box.w/2)*.012;
}

// Guard against a provider that answers every subrange with the same
// line rectangle, or returns an insertion point at the beginning of a line.
static inline bool tlOverlaps(TLBox a,TLBox b){
    if(!tlUsable(a)||!tlUsable(b))return false;
    double dx=fmin(a.x+a.w,b.x+b.w)-fmax(a.x,b.x);
    double dy=fmin(a.y+a.h,b.y+b.h)-fmax(a.y,b.y);
    return dx>.52*fmin(a.w,b.w)&&dy>.52*fmin(a.h,b.h);
}
static inline bool tlWordBox(TLBox b,size_t n,double x,double y){
    if(!tlUsable(b)||!n||!tlHit(b,x,y,1.5,3.5))return false;
    return b.w<=n*fmax(12.0,b.h*1.2)+4 && b.h<=fmax(55,b.w*3.5);
}
static inline bool tlVerifiedRange(TLBox word,TLBox glyph,TLBox other,
        size_t n,double x,double y){
    if(!tlWordBox(word,n,x,y)||tlOverlaps(word,other))return false;
    if(!tlUsable(glyph))return tlUsable(other);
    if(glyph.w>fmax(18,glyph.h*1.65))return false;
    // Some editors collapse every character into one box. Never accept
    // that rectangle as evidence for a particular word in a sentence.
    if(n>=3&&glyph.w>=.85*word.w)return false;
    return tlHit(glyph,x,y,fmax(2,glyph.w*.6),3.5);
}
// Returns one index, not the first candidate with a finite distance.
// Overlapping boxes, ties or missing per-word geometry are inconclusive.
static inline int tlChoose(const TLBox *rects,int count,double x,double y){
    int picked=-1;
    double score=INFINITY;
    bool ambiguous=false;
    for(int i=0;i<count;i++){
        double d=tlDistance(rects[i],x,y);
        if(!isfinite(d))continue;
        if(d+.001<score){picked=i;score=d;ambiguous=false;}
        else if(fabs(score-d)<.001)ambiguous=true;
    }
    if(picked<0||ambiguous)return -1;
    for(int i=0;i<count;i++)
        if(i!=picked&&tlOverlaps(rects[picked],rects[i]))return -1;
    return picked;
}
