/* Restrict application to conventional single-scan 8-bit JPEG baseline 1920x1080.
 * Full Wuffs decode is independently required before any digest is accepted. */
#ifndef BGL_JPEG_SAFE_H
#define BGL_JPEG_SAFE_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "tgc.h"
#define BGL_JPEG_HASH 32
static inline void bgl_digest(const uint8_t *p,size_t n,uint8_t out[32]){
    tgc_sha256 h;tgc_sha256_init(&h);tgc_sha256_update(&h,p,n);tgc_sha256_final(&h,out);
}
static inline int bgl_jpeg_safe(const uint8_t *p,size_t n){
    if(!p||n<24||n>4u*1024u*1024u||p[0]!=0xff||p[1]!=0xd8)return 0;
    size_t pos=2;unsigned sof=0,app0=0,app14=0;uint8_t ids[3]={0};
    while(pos+4<=n){
        if(p[pos++]!=0xff)return 0;
        while(pos<n&&p[pos]==0xff)pos++;
        if(pos+3>n)return 0;
        unsigned m=p[pos++];size_t z=(size_t)p[pos]*256+p[pos+1];
        if(z<2||z>n-pos)return 0;
        const uint8_t *q=p+pos+2;size_t k=z-2;pos+=z;
        if(m==0xc0){
            if(sof++||k!=15||q[0]!=8||q[1]!=4||q[2]!=56||q[3]!=7||q[4]!=128||q[5]!=3)return 0;
            for(unsigned i=0;i<3;i++){ids[i]=q[6+3*i];if(ids[i]!=(uint8_t)(i+1)||q[7+3*i]==0||q[8+3*i]>3)return 0;}
        }else if(m==0xda){
            if(sof!=1||k!=10||q[0]!=3||q[1]!=ids[0]||q[3]!=ids[1]||q[5]!=ids[2]||q[7]!=0||q[8]!=63||q[9]!=0)return 0;
            while(pos<n){
                if(p[pos++]!=0xff)continue;
                while(pos<n&&p[pos]==0xff)pos++;
                if(pos>=n)return 0;
                unsigned x=p[pos++];if(x==0||(x>=0xd0&&x<=0xd7))continue;
                return x==0xd9&&pos==n;
            }
            return 0;
        }else if(m==0xe0){if(app0++||k!=14||memcmp(q,"JFIF\0",5)||q[12]||q[13])return 0;
        }else if(m==0xee){if(app14++||k!=12||memcmp(q,"Adobe",5)||q[11]!=1)return 0;
        }else if(m!=0xdb&&m!=0xc4&&m!=0xdd){return 0;}
    }
    return 0;
}
#endif
