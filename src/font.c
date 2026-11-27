#include "font.h"
#include <ctype.h>
#include <stddef.h>

/* Tiny hand-built 5x7 font. Lowercase is rendered as uppercase on purpose. */
typedef struct { char c; uint8_t row[7]; } Glyph;
#define G(ch,a,b,c,d,e,f,g) {ch,{a,b,c,d,e,f,g}}
static const Glyph glyphs[] = {
G(' ',0,0,0,0,0,0,0), G('!',4,4,4,4,4,0,4), G('"',10,10,0,0,0,0,0),
G('#',10,31,10,10,31,10,0), G('%',17,2,4,8,17,0,0), G('&',12,18,20,8,21,18,13),
G('\'',4,4,0,0,0,0,0), G('(',2,4,8,8,8,4,2), G(')',8,4,2,2,2,4,8),
G('*',0,21,14,31,14,21,0), G('+',0,4,4,31,4,4,0), G(',',0,0,0,0,0,4,8),
G('-',0,0,0,31,0,0,0), G('.',0,0,0,0,0,0,4), G('/',1,2,4,8,16,0,0),
G('0',14,17,19,21,25,17,14), G('1',4,12,4,4,4,4,14), G('2',14,17,1,2,4,8,31),
G('3',30,1,1,14,1,1,30), G('4',2,6,10,18,31,2,2), G('5',31,16,16,30,1,1,30),
G('6',14,16,16,30,17,17,14), G('7',31,1,2,4,8,8,8), G('8',14,17,17,14,17,17,14),
G('9',14,17,17,15,1,1,14), G(':',0,4,0,0,4,0,0), G(';',0,4,0,0,4,4,8),
G('<',2,4,8,16,8,4,2), G('=',0,0,31,0,31,0,0), G('>',8,4,2,1,2,4,8),
G('?',14,17,1,2,4,0,4), G('@',14,17,23,21,23,16,14),
G('A',14,17,17,31,17,17,17), G('B',30,17,17,30,17,17,30), G('C',14,17,16,16,16,17,14),
G('D',28,18,17,17,17,18,28), G('E',31,16,16,30,16,16,31), G('F',31,16,16,30,16,16,16),
G('G',14,17,16,23,17,17,15), G('H',17,17,17,31,17,17,17), G('I',14,4,4,4,4,4,14),
G('J',7,2,2,2,2,18,12), G('K',17,18,20,24,20,18,17), G('L',16,16,16,16,16,16,31),
G('M',17,27,21,21,17,17,17), G('N',17,25,21,19,17,17,17), G('O',14,17,17,17,17,17,14),
G('P',30,17,17,30,16,16,16), G('Q',14,17,17,17,21,18,13), G('R',30,17,17,30,20,18,17),
G('S',15,16,16,14,1,1,30), G('T',31,4,4,4,4,4,4), G('U',17,17,17,17,17,17,14),
G('V',17,17,17,17,17,10,4), G('W',17,17,17,21,21,21,10), G('X',17,17,10,4,10,17,17),
G('Y',17,17,10,4,4,4,4), G('Z',31,1,2,4,8,16,31),
G('[',14,8,8,8,8,8,14), G('\\',16,8,4,2,1,0,0), G(']',14,2,2,2,2,2,14),
G('^',4,10,17,0,0,0,0), G('_',0,0,0,0,0,0,31), G('`',8,4,0,0,0,0,0),
G('{',2,4,4,8,4,4,2), G('|',4,4,4,4,4,4,4), G('}',8,4,4,2,4,4,8), G('~',0,0,9,22,0,0,0)
};
#undef G

static const uint8_t *find_glyph(char c) {
    if (c >= 'a' && c <= 'z') c = (char)toupper((unsigned char)c);
    for (size_t i=0; i<sizeof(glyphs)/sizeof(glyphs[0]); ++i)
        if (glyphs[i].c == c) return glyphs[i].row;
    return glyphs[0].row;
}

static void px(uint32_t *fb,int w,int h,int x,int y,uint32_t c) {
    if (x>=0 && y>=0 && x<w && y<h) fb[y*w+x]=c;
}

void draw_text(uint32_t *fb,int fbw,int fbh,int x,int y,const char *s,uint32_t color,int scale) {
    if (scale < 1) scale = 1;
    int ox=x;
    for (; *s; ++s) {
        if (*s=='\n') { y += 8*scale; x=ox; continue; }
        const uint8_t *g=find_glyph(*s);
        for (int r=0;r<7;r++) for (int col=0;col<5;col++) if (g[r] & (1u<<(4-col)))
            for (int yy=0;yy<scale;yy++) for (int xx=0;xx<scale;xx++)
                px(fb,fbw,fbh,x+col*scale+xx,y+r*scale+yy,color);
        x += 6*scale;
    }
}

int text_width(const char *s,int scale) {
    int n=0,max=0;
    for (;*s;s++) { if (*s=='\n'){if(n>max)max=n;n=0;} else n++; }
    if(n>max)max=n;
    return max*6*scale;
}


void draw_text_compact(uint32_t *fb,int fbw,int fbh,int x,int y,const char *s,uint32_t color) {
    /* Readable 4x6 terminal face derived from the 5x7 master glyphs.
       Horizontal compression merges the two centre columns; the bottom
       diagonal/detail rows are merged once. The 5x7 UI font uses a 6x8 cell,
       while this terminal face uses a 5x7 cell, yielding a much denser shell
       without sacrificing the deliberately chunky bitmap character. */
    static const int c0[4]={0,1,3,4}, c1[4]={0,2,3,4};
    static const int r0[6]={0,1,2,3,4,6}, r1[6]={0,1,2,3,5,6};
    int ox=x;
    for(;*s;++s){
        if(*s=='\n'){ y+=7; x=ox; continue; }
        const uint8_t *g=find_glyph(*s);
        for(int r=0;r<6;r++) for(int col=0;col<4;col++){
            int on=0;
            for(int sr=r0[r];sr<=r1[r]&&!on;sr++)
                for(int sc=c0[col];sc<=c1[col];sc++)
                    if(g[sr] & (1u<<(4-sc))){on=1;break;}
            if(on) px(fb,fbw,fbh,x+col,y+r,color);
        }
        x+=5;
    }
}

int text_width_compact(const char *s) {
    int n=0,max=0;
    for(;*s;s++){ if(*s=='\n'){if(n>max)max=n;n=0;} else n++; }
    if(n>max)max=n;
    return max*5;
}
