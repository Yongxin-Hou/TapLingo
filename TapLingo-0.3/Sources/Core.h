// TapLingo • word boundaries and recognition of a single three-finger tap.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
typedef struct {size_t start, length;} TLSpan;
static bool letter(uint16_t c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z');}
static bool glue(uint16_t c){return c=='\''||c=='-'||c==0x2019||c==0x2010||c==0x2011;}
static bool part(const uint16_t *s,size_t n,size_t i){
    return i<n&&(letter(s[i])||(i>0&&i+1<n&&glue(s[i])&&letter(s[i-1])&&letter(s[i+1])));
}
static bool tooClose(uint16_t c){return c=='@'||c=='_'||(c>='0'&&c<='9')||c=='/';}
static TLSpan wordAt(const uint16_t *s,size_t n,size_t pos){
    const TLSpan none={0,0};
    if(!n||pos>=n||!part(s,n,pos))return none;
    size_t lo=pos,hi=pos+1;
    while(lo&&part(s,n,lo-1))--lo;
    while(hi<n&&part(s,n,hi))++hi;
    if(hi-lo>55||(lo&&tooClose(s[lo-1]))||(hi<n&&tooClose(s[hi])))return none;
    return (TLSpan){lo,hi-lo};
}
// Layout used by Apple's optional MultitouchSupport contact callback (arm64 / x86_64).
typedef struct {uint32_t frame;double timestamp;int32_t path,state,identifier,hand;
    float x,y,vx,vy,force;int32_t reserved;float angle,major,minor,absX,absY,absVX,absVY;
    int32_t other[2];float density;} Touch;
_Static_assert(sizeof(Touch)==96,"unexpected contact layout");
typedef struct {bool started,three,aborted;double start,last;float x,y;} Tap;
static bool advanceTap(Tap *s,int n,double now,float x,float y){
    if(!isfinite(now)||!isfinite(x)||!isfinite(y)){*s=(Tap){0};return false;}
    if(s->started&&(now<s->last||now-s->last>0.4))*s=(Tap){0};
    if(!n){
        bool ok=s->started&&s->three&&!s->aborted&&now-s->start<=0.32&&now-s->start>=0.014;
        *s=(Tap){0};return ok;
    }
    if(!s->started){s->start=now;s->started=true;}
    s->last=now;
    if(n>3||now-s->start>0.32)s->aborted=true;
    if(n==3){
        if(!s->three){s->x=x;s->y=y;s->three=true;if(now-s->start>0.16)s->aborted=true;}
        if(fabs(x-s->x)>0.041||fabs(y-s->y)>0.054)s->aborted=true;
    }
    return false;
}
