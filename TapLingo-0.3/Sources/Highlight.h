// Works on an in-memory RGBA raster in row-major order. No screen permissions
// are acquired by this code. The caller supplies a small, opted-in screen crop.
#pragma once
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
typedef struct { int x,y,w,h; } TLHighlight;
static inline int tlYellow(const uint8_t *p){
    int r=p[0],g=p[1],b=p[2];
    return r>158&&g>145&&r-b>64&&g-b>48&&r-g<80&&g-r<40;
}
// Locate the single connected yellow patch underneath the original pointer.
// The containing background remains connected around the dark glyphs.
static TLHighlight tlDetect(const uint8_t *pixels,int w,int h,double x,double y,double scale){
    TLHighlight found={0};
    if(!pixels||w<4||h<4||w>4096||h>768||scale<=0||!isfinite(scale)||
       !isfinite(x)||!isfinite(y)||x<0||y<0||x>=w||y>=h)return found;
    uint8_t *mask=malloc((size_t)w*h);
    int *queue=malloc((size_t)w*h*sizeof(int));
    if(!mask||!queue){free(mask);free(queue);return found;}
    for(int i=0;i<w*h;i++)mask[i]=(uint8_t)tlYellow(pixels+4*i);
    double best=INFINITY;
    for(int i=0;i<w*h;i++){
        if(!mask[i])continue;
        int l=w,r=-1,t=h,b=-1,n=1;
        mask[i]=0;queue[0]=i;
        for(int k=0;k<n;k++){
            int v=queue[k],u=v%w,row=v/w;
            if(u<l)l=u;
            if(u>r)r=u;
            if(row<t)t=row;
            if(row>b)b=row;
            int next[4]={u?v-1:-1,u<w-1?v+1:-1,row?v-w:-1,row<h-1?v+w:-1};
            for(int j=0;j<4;j++){
                int q=next[j];
                if(q>=0&&mask[q]){mask[q]=0;queue[n++]=q;}
            }
        }
        int bw=r+1-l,bh=b+1-t;
        if(bw<4*scale||bh<7*scale||bh>62*scale||bw>400*scale||bw<bh*.13)continue;
        if(l==0||r==w-1||t==0||b==h-1||n<.29*bw*bh)continue;
        double dx=fmax(0,fabs(x-(l+r+1)*.5)-bw*.5);
        double dy=fmax(0,fabs(y-(t+b+1)*.5)-bh*.5);
        if(dx>3*scale||dy>5*scale)continue;
        double distance=8*dx+10*dy+fabs(y-(t+b+1)*.5)+.01*fabs(x-(l+r+1)*.5);
        if(distance<best){found=(TLHighlight){l,t,bw,bh};best=distance;}
    }
    free(mask);free(queue);return found;
}
// Normalise the detected box into a padded, high-contrast single word.
// Yellow and white both have bright red and green channels.
static uint8_t *tlIsolate(const uint8_t *pixels,int width,int height,TLHighlight box,int *ow,int *oh){
    if(!pixels||width<1||height<1||width>4096||height>768||
       box.w<=0||box.h<=0||box.x<0||box.y<0||
       box.x>width-box.w||box.y>height-box.h)return NULL;
    int factor=box.h<24?4:box.h<42?3:box.h<65?2:1;
    int pad=16,w=box.w*factor+pad*2,h=box.h*factor+pad*2;
    uint8_t *out=malloc((size_t)w*h);
    if(!out)return NULL;
    memset(out,255,(size_t)w*h);
    int dark=0;
    for(int j=0;j<box.h;j++)for(int i=0;i<box.w;i++){
        const uint8_t *p=pixels+4*((box.y+j)*width+box.x+i);
        int v=(int)fmax(p[0],p[1]);
        if(v<138)dark++;
        int shade=v>=198?255:(v<=28?0:(v-28)*255/170);
        for(int k=0;k<factor;k++)
            memset(out+(pad+j*factor+k)*w+pad+i*factor,shade,(size_t)factor);
    }
    if(dark<2||dark>.65*box.w*box.h){free(out);return NULL;}
    *ow=w;*oh=h;return out;
}
