// Runs the viewer's layout detectors on saved Chrome frames (BMPs from grab.exe watch).
// Usage: detecttest.exe <frame.bmp>...
#include "Portrait.cpp"
#include <cstdio>
static std::vector<unsigned char> loadBmp(const char* path,int& w,int& h){
    FILE* f=fopen(path,"rb");if(!f){w=h=0;return {};}
    BITMAPFILEHEADER fh;BITMAPINFOHEADER ih;fread(&fh,sizeof fh,1,f);fread(&ih,sizeof ih,1,f);
    w=ih.biWidth;h=-ih.biHeight;std::vector<unsigned char> px((size_t)w*h*4);
    fseek(f,fh.bfOffBits,SEEK_SET);fread(px.data(),1,px.size(),f);fclose(f);return px;
}
int main(int argc,char**argv){
    for(int i=1;i<argc;i++){
        int w,h;auto px=loadBmp(argv[i],w,h);
        if(px.empty()){printf("%s: unreadable\n",argv[i]);continue;}
        int limit=std::min(h,sampleRows);
        Pixels p{px.data(),w*4,w,limit};
        b={};bool classic=panesClassic(p,std::min(limit,800));Bounds bc=b;
        b={};bool tolerant=panesTolerant(p,std::min(limit,800));Bounds bt=b;
        b={};bool gap=panesByGap(p,limit);Bounds bg=b;
        b={};algroWhole=false;bool dock=algroDock(p,limit);printf("algro=%d whole=%d [%d %d %d %d y%d]  ",dock,algroWhole,b.left,b.end,b.right,b.edge,b.y);
        static Bounds held;static bool has=false;b=held;bool still=has&&panesStill(p,limit);bool lc=leetcodePanes(p,limit,has);if(lc){held=b;has=true;}
        printf("leetcode=%d still=%d [%d %d %d %d y%d]  ",lc,still,b.left,b.end,b.right,b.edge,b.y);
        cb={};bool cses=csesColumn(p,limit);
        printf("%s %dx%d  classic=%d [%d %d %d %d y%d]  tolerant=%d [%d %d %d %d y%d]  cses=%d [%d %d top%d]  gap=%d [%d %d %d %d y%d]\n",
            strrchr(argv[i],'\\')?strrchr(argv[i],'\\')+1:argv[i],w,h,
            classic,bc.left,bc.end,bc.right,bc.edge,bc.y,tolerant,bt.left,bt.end,bt.right,bt.edge,bt.y,cses,cb.left,cb.right,cb.top,gap,bg.left,bg.end,bg.right,bg.edge,bg.y);
    }
}
