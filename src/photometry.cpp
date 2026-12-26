#include "photometry.hpp"
#include <stb_image.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace zh {
namespace {
using Byte=unsigned char;
using Image=std::unique_ptr<Byte,decltype(&stbi_image_free)>;
constexpr int side=1024;
Image readRGB(const std::string& file){
    int w=0,h=0,channels;
    Image pixels(stbi_load(file.c_str(),&w,&h,&channels,3),stbi_image_free);
    if(!pixels||w!=side||h!=side)throw std::runtime_error("Invalid 1K material map "+file);
    return pixels;
}
void filterArray(bool sky){
    constexpr GLenum map=GL_TEXTURE_2D_ARRAY;
    glTexParameteri(map,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(map,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(map,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(map,GL_TEXTURE_WRAP_T,sky?GL_CLAMP_TO_EDGE:GL_REPEAT);
    glGenerateMipmap(map);
    if(sky)return;
    GLint count=0;
    glGetIntegerv(GL_NUM_EXTENSIONS,&count);
    for(int i=0;i<count;i++){
        auto ext=reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS,i));
        if(ext&&(!std::strcmp(ext,"GL_EXT_texture_filter_anisotropic")||
                  !std::strcmp(ext,"GL_ARB_texture_filter_anisotropic"))){
            GLfloat limit=1;
            glGetFloatv(0x84FF,&limit); // GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT
            glTexParameterf(map,0x84FE,std::min(4.f,limit));
            break;
        }
    }
}
void uploadMaterials(){
    // Keep the same order as the material IDs in photo_materials.glsl.
    constexpr const char* names[]={
        "brick_wall_08",
        "stone_tile_wall",
        "dark_wood",
        "rough_wood",
        "concrete_moss",
        "grey_roof_tiles",
        "bark_willow",
        "grey_plaster_03",
        "granite_wall",
        "granite_tile_03",
        "cobblestone_floor_08",
        "mossy_stone_wall"
    };
    constexpr GLenum map=GL_TEXTURE_2D_ARRAY;
    glTexImage3D(map,0,GL_RGBA8,side,side,2*int(std::size(names)+1),0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    std::vector<Byte> data(8*side*side);
    int layer=0;
    for(auto name:names){
        std::string path=std::string("assets/pbr/")+name;
        auto base=readRGB(path+"_Diffuse.jpg");
        auto normal=readRGB(path+"_nor_gl.jpg");
        auto arm=readRGB(path+"_arm.jpg");
        for(int y=0;y<side;y++)for(int x=0;x<side;x++){
            // Flip all three maps together to keep the OpenGL +Y normal convention.
            int src=((side-1-y)*side+x)*3;
            int even=(y*side+x)*4,odd=even+side*side*4;
            std::memcpy(&data[even],base.get()+src,3);
            data[even+3]=arm.get()[src];
            data[odd]=normal.get()[src];
            data[odd+1]=normal.get()[src+1];
            data[odd+2]=arm.get()[src+1];
            data[odd+3]=arm.get()[src+2];
        }
        glTexSubImage3D(map,0,0,0,layer,side,side,2,GL_RGBA,GL_UNSIGNED_BYTE,data.data());
        layer+=2;
    }
    // The additional two layers are an atlas of individual broadleaf scans.
    const std::string stem="assets/pbr/island_tree_03_leaves_";
    Image base=readRGB(stem+"diff.jpg");
    Image alpha=readRGB(stem+"alpha.jpg");
    Image normal=readRGB(stem+"nor_gl.jpg");
    for(int i=0;i<side*side;i++){
        int dest=4*i,detail=dest+side*side*4;
        std::memcpy(data.data()+dest,base.get()+i*3,3);
        data[dest+3]=alpha.get()[i*3];
        std::memcpy(data.data()+detail,normal.get()+i*3,3);
        data[detail+3]=255;
    }
    glTexSubImage3D(map,0,0,0,layer,side,side,2,GL_RGBA,GL_UNSIGNED_BYTE,data.data());
    filterArray(false);
}
void uploadSkies(){
    constexpr const char* names[]={
        "kloofendal_48d_partly_cloudy_puresky",
        "industrial_sunset_02_puresky",
        "kloofendal_overcast_puresky"
    };
    constexpr int height=side/2;
    constexpr GLenum map=GL_TEXTURE_2D_ARRAY;
    glTexImage3D(map,0,GL_RGB16F,side,height,int(std::size(names)),0,GL_RGB,GL_FLOAT,nullptr);
    std::vector<float> pixels(side*height*3),values;
    int layer=0;
    for(auto name:names){
        int w=0,h=0,channels;
        std::string path=std::string("assets/pbr/")+name+".hdr";
        std::unique_ptr<float,decltype(&stbi_image_free)> hdr(
            stbi_loadf(path.c_str(),&w,&h,&channels,3),stbi_image_free);
        if(!hdr||w!=side||h!=height)throw std::runtime_error("Invalid 1K sky map "+path);
        // Calibrate to the median upper-hemisphere luminance. The brightest
        // azimuth in a capture follows the live sun, not a fixed compass point.
        float peak=-1.f;
        int origin=0;
        values.clear();
        for(int y=0;y<h/2;y++)for(int x=0;x<w;x++){
            const float* p=hdr.get()+3*(y*w+x);
            float intensity=.2126f*p[0]+.7152f*p[1]+.0722f*p[2];
            if(intensity>peak){peak=intensity;origin=x;}
            if(y>h/12)values.push_back(intensity);
        }
        auto middle=values.begin()+values.size()/2;
        std::nth_element(values.begin(),middle,values.end());
        float scale=1.f/std::max(.00001f,*middle);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            const float* p=hdr.get()+3*(y*w+(x+origin)%w);
            // Suppress the recorded solar disk. Its apparent size, visibility
            // and elevation are computed analytically in the sky shader.
            float a=scale*std::max({p[0],p[1],p[2]});
            float k=scale/(1.f+.162f*std::max(0.f,a-2.f));
            for(int c=0;c<3;c++)pixels[3*(y*w+x)+c]=p[c]*k;
        }
        glTexSubImage3D(map,0,0,0,layer++,side,height,1,GL_RGB,GL_FLOAT,pixels.data());
    }
    filterArray(true);
}
}
Mesh leafSpray(){
    // Uneven shoots, each with a tapered woody centre and alternating leaves.
    // Card UVs select different individual blades, all attached at the petiole.
    Mesh m;
    std::mt19937 rng(8642);
    auto variation=[&](){return float(rng()>>8)/16777216.f;};
    constexpr int shoots=21;
    constexpr int rectangles[][4]={{11,155,14,509},{163,341,23,411},
                                  {363,501,25,378},{523,671,43,376},{704,843,14,430}};
    for(int i=0;i<shoots;i++){
        float a=i*2.39996f;
        float y=((i*13)%shoots+.5f)*2.f/shoots-1.f;
        vec3 outward=radial(a)*std::sqrt(1-y*y)+up(y),side=radial(a+PI*.5f);
        vec3 bent=glm::normalize(outward+side*(variation()-.5f)*.7f+up(.12f));
        vec3 tip=bent*(.72f+.44f*variation());
        vec3 root=tip*.108f;
        auto point=[&](vec3 p){return Vertex{p,up(1),vec2(-1),vec4(1),root};};
        m.quad(point(root-side*.008f),point(root+side*.008f),
               point(tip+side*.003f),point(tip-side*.003f));
        for(int j=0;j<11;j++){
            float t=(j+1.f)/11;
            vec3 pivot=glm::mix(root,tip,t);
            float sign=j%2==0?1.f:-1.f;
            float size=(.20f+.18f*variation())*(1.f-.26f*t);
            vec3 axis=glm::normalize(bent*(.36f+.49f*t)+side*(sign*(.92f-.51f*t))+up(variation()-.58f));
            vec3 direction=glm::normalize(outward*.59f+up(.84f)+side*(variation()-.5f));
            vec3 w=glm::normalize(glm::cross(axis,direction));
            vec3 n=glm::normalize(glm::cross(w,axis)+direction*.85f);
            w*=size*(.213f+.12f*variation());
            vec3 end=pivot+axis*size;
            auto& box=rectangles[rng()%std::size(rectangles)];
            float tone=.693f+.331f*variation()+.13f*t;
            auto v=[&](vec3 p,int col,int row,vec3 normal){
                return Vertex{p,normal,vec2(box[col],box[row])/1024.f,vec4(vec3(tone),0),pivot};
            };
            vec3 s=glm::normalize(n-axis*.29f),e=glm::normalize(n+axis*.29f);
            m.quad(v(pivot-w,0,3,s),v(pivot+w,1,3,s),v(end+w,1,2,e),v(end-w,0,2,e));
        }
    }
    return m;
}
Photometry::Photometry(){
    glGenTextures(1,&materials);
    glGenTextures(1,&skies);
    glActiveTexture(GL_TEXTURE14);
    glBindTexture(GL_TEXTURE_2D_ARRAY,materials);
    uploadMaterials();
    glActiveTexture(GL_TEXTURE15);
    glBindTexture(GL_TEXTURE_2D_ARRAY,skies);
    uploadSkies();
}
Photometry::~Photometry(){
    glDeleteTextures(1,&materials);
    glDeleteTextures(1,&skies);
}
void Photometry::bind() const{
    glActiveTexture(GL_TEXTURE14);
    glBindTexture(GL_TEXTURE_2D_ARRAY,materials);
    glActiveTexture(GL_TEXTURE15);
    glBindTexture(GL_TEXTURE_2D_ARRAY,skies);
}
}
