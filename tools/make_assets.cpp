/* One-time procedural material and original OBJ generation. Outputs are bundled.
   g++ -std=c++17 -O2 -Ibuild/_deps/imgui-src -Ibuild/_deps/glfw-src/deps
        tools/make_assets.cpp -o build/make_assets.exe */
#define STB_TRUETYPE_IMPLEMENTATION
#include <imstb_truetype.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>
#include <fstream>
#include <iostream>

std::mt19937 gen(451);
float rnd(){return float(gen()>>8)/16777216.f;}
float lattice[256][256];
float mix(float a,float b,float t){return a+(b-a)*t;}
float noise(float u,float v,int period){
    float x=u*period,y=v*period;
    int i=int(x),j=int(y); x-=i;y-=j;
    x=x*x*(3-2*x);y=y*y*(3-2*y);
    auto n=[=](int i,int j){return lattice[i%period][j%period];};
    return mix(mix(n(i,j),n(i+1,j),x),mix(n(i,j+1),n(i+1,j+1),x),y);
}
void materials(){
    for(auto& row:lattice)for(auto& f:row)f=rnd();
    const int N=512;
    std::vector<unsigned char> pixels(N*N*4);
    for(int j=0;j<N;j++)for(int i=0;i<N;i++){
        float u=i/float(N),v=j/float(N);
        auto p=pixels.data()+4*(j*N+i);
        float f=.45f*noise(u,v,8)+.25f*noise(v,u,16)+.15f*noise(u,v,32)+
                .09f*noise(v,u,64)+.04f*noise(u,v,128)+.02f*noise(u,v,256);
        p[0]=int(f*255); p[1]=int(noise(u,v,32)*255);p[2]=int(rnd()*255);
    }
    // A spray of pointed leaves with small clearings, used on 3D canopy cards.
    for(int i=0;i<135;i++){
        float a=rnd()*6.283f,r=sqrtf(rnd())*197;
        float x=256+cosf(a)*r,y=256+sinf(a)*r;
        a+=rnd()*2-1;
        float len=26+rnd()*35,w=len*(.32f+.22f*rnd()),shade=.66f+.34f*rnd();
        for(int j=-65;j<=65;j++)for(int k=-65;k<=65;k++){
            int xx=int(x)+j,yy=int(y)+k;
            if(xx<0||yy<0||xx>=N||yy>=N)continue;
            float u=(cosf(a)*j+sinf(a)*k)/len,v=(-sinf(a)*j+cosf(a)*k)/w;
            if(u*u+fabsf(v)<1) pixels[(yy*N+xx)*4+3]=int(shade*(v>0?255:224));
        }
    }
    stbi_write_png("assets/surface.png",N,N,4,pixels.data(),N*4);
}
void lettering(const char* path){
    std::ifstream file(path,std::ios::binary);
    std::vector<unsigned char> data((std::istreambuf_iterator<char>(file)),{});
    stbtt_fontinfo font{};
    if(data.empty()||!stbtt_InitFont(&font,data.data(),0))throw std::runtime_error("Missing font");
    std::u32string text=U"酒茶春夏秋冬福月枕河风荷暖香归舟"
                        U"听雨阁桂花酿云水居桃源记"
                        U"兰亭茶锦绣坊醉月楼松风堂"
                        U"望月桥听雨桥风荷廊";
    if(text.size()>64)throw std::runtime_error("Calligraphy atlas exhausted");
    const int dim=128,N=dim*8;
    std::vector<unsigned char> pixels(N*N);
    for(int k=0;k<int(text.size());k++){
        int w,h;
        float s=stbtt_ScaleForPixelHeight(&font,127);
        auto raw=stbtt_GetCodepointBitmap(&font,0,s,text[k],&w,&h,nullptr,nullptr);
        for(int j=0;j<h;j++)for(int i=0;i<w;i++){
            int x=k%8*dim+(dim-w)/2+i, y=k/8*dim+(dim-h)/2+h-1-j;
            if(x>=0&&x<N&&y>=0&&y<N)pixels[y*N+x]=raw[j*w+i];
        }
        stbtt_FreeBitmap(raw,nullptr);
    }
    stbi_write_png("assets/brush.png",N,N,1,pixels.data(),N);
}
void stoneLamp(){
    std::ofstream obj("assets/stone_lamp.obj");
    obj<<"# Original stone garden lantern, dimensions in metres\no garden_light\ns off\n";
    int start=1;
    auto level=[&](float x,float z,float r,float R,float y,float Y,int n){
        for(int j=0;j<=1;j++)for(int i=0;i<n;i++){
            float a=(2*i+1)*3.14159265f/n;
            obj<<"v "<<x+cosf(a)*(j?R:r)<<" "<<(j?Y:y)<<" "<<z+sinf(a)*(j?R:r)<<"\n";
        }
        for(int i=0;i<n;i++){
            int a=start+i,b=start+(i+1)%n;
            obj<<"f "<<a<<" "<<a+n<<" "<<b+n<<" "<<b<<"\n";
        }
        for(int i=1;i<n-1;i++){
            obj<<"f "<<start<<" "<<start+i<<" "<<start+i+1<<"\n";
            obj<<"f "<<start+n<<" "<<start+n+i+1<<" "<<start+n+i<<"\n";
        }
        start+=2*n;
    };
    level(0,0,.41,.39,0,.13,8);
    level(0,0,.33,.175,.13,.25,8);
    level(0,0,.153,.127,.24,.67,8);
    level(0,0,.154,.32,.64,.78,8);
    level(0,0,.405,.405,.78,.86,4);
    for(int i:{-1,1})for(int j:{-1,1})level(i*.17f,j*.17f,.048,.048,.86,1.18,4);
    level(0,0,.385,.53,1.18,1.23,4);
    level(0,0,.53,.18,1.23,1.34,4);
    level(0,0,.18,.089,1.34,1.42,4);
    level(0,0,.062,.109,1.41,1.47,8);
    level(0,0,.109,.009,1.47,1.53,8);
}
int main(int argc,char** argv){
    materials();stoneLamp();
    lettering(argc>1?argv[1]:"C:/Windows/Fonts/STXINGKA.TTF");
}

