// Render the Dock icon from the same pixel art as the landing site.
#include "draw.h"
#include <png.h>

enum { S = 80 };

static bool write_icon(Canvas c,int size,int scale,const char *folder) {
    char file[4096];
    snprintf(file,sizeof file,"%s/icon_%dx%d%s.png",folder,size,size,scale==2?"@2x":"");
    int width=size*scale;
    png_image im={.version=PNG_IMAGE_VERSION,.width=width,.height=width,.format=PNG_FORMAT_RGBA};
    unsigned char *data=calloc(1,PNG_IMAGE_SIZE(im));
    if(!data)return false;
    int n=width>=256?2:width>=64?4:8;
    for(int y=0;y<width;y++)for(int x=0;x<width;x++){
        int red=0,green=0,blue=0,count=0;
        for(int b=0;b<n;b++)for(int a=0;a<n;a++){
            double u=((x+(a+.5)/n)/width-.5)/.824,v=((y+(b+.5)/n)/width-.5)/.824;
            double i=fmax(0,fabs(u)-.27),j=fmax(0,fabs(v)-.27);
            if(i*i*i+j*j*j>.23*.23*.23)continue;
            int xx=bound((int)((u+.5)*S),0,S-1),yy=bound((int)((v+.5)*S),0,S-1);
            Color tint=c.pixels[yy*S+xx];
            if(v<-.491)tint=mix(tint,0xfff5eb,60);
            if(v>.488)tint=mix(tint,0x080c19,90);
            red+=tint>>16;green+=(tint>>8)&255;blue+=tint&255;count++;
        }
        if(count==0)continue;
        unsigned char *out=data+4*(y*width+x);
        out[0]=red/count;out[1]=green/count;out[2]=blue/count;out[3]=255*count/(n*n);
    }
    bool ok=png_image_write_to_file(&im,file,0,data,0,NULL);
    free(data);png_image_free(&im);
    return ok;
}

int main(int argc,char **argv){
    if(argc!=2)return 2;
    Canvas c=canvas(S,S);
    for(int y=0;y<S;y++)box(&c,0,y,S,1,mix(0x13142f,0x743b84,y*4));
    for(int i=0;i<220;i++){
        uint32_t h=scramble(i+8);
        dot(&c,h%S,(h>>16)%S,0xacecff,(h>>8)&255);
    }
    glow(&c,40,37,45,0xfc5e80,177);
    disk(&c,40,40,31,0xffa868);
    for(int y=9;y<71;y++){
        int radius=(int)sqrt(31*31-(y-40)*(y-40));
        box(&c,40-radius,y,2*radius+1,1,mix(0xffeb9d,0xef4e59,(y-9)*5));
        if(y>41&&y%5<2)shade(&c,0,y,S,1,0x101433,156);
    }
    box(&c,0,64,S,16,0x101529);
    box(&c,1,64,78,1,0x77d7eb);
    for(int i=0;i<78;i+=4)box(&c,i,66,3,4+scramble(i)%14,0x242b4a);
    glow(&c,40,67,24,0x30beff,104);
    draw_hub(&c,40,65,1,3.3,false);
    int sizes[]={16,32,128,256,512};
    for(int j=0;j<COUNT(sizes);j++)for(int k=1;k<=2;k++)if(!write_icon(c,sizes[j],k,argv[1]))return 1;
    dispose(&c);
    return 0;
}
