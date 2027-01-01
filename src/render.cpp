#include "render.hpp"
#include "canoe.hpp"
#include "bell.hpp"
#include "camera_rig.hpp"
#include "traveler.hpp"
#include "footprints.hpp"
#include "water_trail.hpp"
#include "waterway.hpp"
#include "photometry.hpp"
#include "paint_texture.hpp"
#include "reflection_bounds.hpp"
#include "panel_ranges.hpp"
#include "occlusion.hpp"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/type_ptr.hpp>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <stb_image.h>
#include <stb_image_write.h>
#include <filesystem>

namespace zh {
namespace {
// Disabled in normal play. Read the preceding benchmark frame only after
// --benchmark's existing fence, avoiding a CPU/GPU sync between passes.
struct Timing {
    enum Stage { Start, Prepare, ShadowMaps, Reflections, Opaque, Sprites, Glow, Ink, Finish, Count };
    GLuint stamps[Count]{};
    double total[Count]{};
    unsigned frames=0;
    bool active=false,ready=false;
    void collect(){
        if(!ready)return;
        GLuint64 previous=0;
        for(int i=0;i<Count;i++){
            GLuint64 t;
            glGetQueryObjectui64v(stamps[i],GL_QUERY_RESULT,&t);
            if(i&&t>=previous)total[i]+=double(t-previous)*.000001;
            previous=t;
        }
        ready=false;frames++;
    }
    void mark(Stage stage){
        if(!active)return;
        if(stage==Start)collect();
        glQueryCounter(stamps[stage],GL_TIMESTAMP);
        if(stage==Finish)ready=true;
    }
    void enable(bool value){
        if(active==value)return;
        if(value){
            glGenQueries(Count,stamps);
            std::fill_n(total,int(Count),0.);
            frames=0;
        }else{
            collect();
            glDeleteQueries(Count,stamps);
            const char* labels[]={"start","prepare","shadows","mirrors","town","water_sky_fx","glow","ink","post"};
            if(frames){
                std::cout<<"GPU ms over "<<frames<<" frames";
                for(int i=1;i<Count;i++)std::cout<<" "<<labels[i]<<"="<<total[i]/frames;
                std::cout<<"\n";
            }
        }
        active=value;
    }
    ~Timing(){if(active)glDeleteQueries(Count,stamps);}
};
std::string source(const std::string& name,int depth=0){
    std::ifstream file("shaders/"+name);
    if(!file||depth>8)throw std::runtime_error("Cannot read shader "+name);
    std::string out,line;
    while(std::getline(file,line)){
        if(line.compare(0,10,"#include \"")==0)
            out+=source(line.substr(10,line.find('"',10)-10),depth+1);
        else out+=line+"\n";
    }
    return out;
}
struct Program {
    GLuint id;
    GLint kind,weather,axis;
    Program(const char* vertex,const char* fragment,const char* variant=nullptr){
        id=glCreateProgram();
        auto attach=[&](GLenum type,const std::string& path){
            GLuint sh=glCreateShader(type);
            std::string src=source(path);
            // GLSL requires #version first. Specialize both stages so the
            // linker can drop unused varyings as well as fragment work.
            src.insert(src.find('\n')+1,"#define ACTOR_SCALE "+std::to_string(travelerScale)+"\n");
            if(variant)src.insert(src.find('\n')+1,std::string("#define ")+variant+"\n");
            const char* code=src.c_str();
            glShaderSource(sh,1,&code,nullptr);
            glCompileShader(sh);
            GLint ok;
            glGetShaderiv(sh,GL_COMPILE_STATUS,&ok);
            if(!ok){
                char log[8192]={};
                glGetShaderInfoLog(sh,sizeof(log),nullptr,log);
                throw std::runtime_error(path+"\n"+log);
            }
            glAttachShader(id,sh);
            glDeleteShader(sh);
        };
        attach(GL_VERTEX_SHADER,vertex);
        if(fragment)attach(GL_FRAGMENT_SHADER,fragment);
        else{
            const char* fields[]={"posedPosition","posedNormal"};
            glTransformFeedbackVaryings(id,2,fields,GL_INTERLEAVED_ATTRIBS);
        }
        glLinkProgram(id);
        GLint ok;
        glGetProgramiv(id,GL_LINK_STATUS,&ok);
        if(!ok){
            char log[8192]={};glGetProgramInfoLog(id,sizeof(log),nullptr,log);
            throw std::runtime_error(std::string(vertex)+" / "+(fragment?fragment:"feedback")+"\n"+log);
        }
        GLuint block=glGetUniformBlockIndex(id,"FrameData");
        if(block!=GL_INVALID_INDEX)glUniformBlockBinding(id,block,0);
        use();
        kind=glGetUniformLocation(id,"kind");
        weather=glGetUniformLocation(id,"weather");
        axis=glGetUniformLocation(id,"axis");
        const char* samplers[]={"surface","brush","irradiance","shadowMap","reflectionMap",
                                "colorMap","normalMap","depthMap","bloomMap","rawShadow","groundMap",
                                "coverMap","puddleMap"};
        for(int i=0;i<13;i++)glUniform1i(glGetUniformLocation(id,samplers[i]),i);
        glUniform1i(glGetUniformLocation(id,"actorShadow"),13);
        glUniform1i(glGetUniformLocation(id,"motionMap"),11);
        glUniform1i(glGetUniformLocation(id,"pondMap"),7);
        glUniform1i(glGetUniformLocation(id,"inkMap"),13);
        glUniform1i(glGetUniformLocation(id,"historyImage"),13);
        glUniform1i(glGetUniformLocation(id,"materialMaps"),14);
        glUniform1i(glGetUniformLocation(id,"paintMap"),14);
        glUniform1i(glGetUniformLocation(id,"skyMaps"),15);
        glUniform1i(glGetUniformLocation(id,"hemisphere"),9);
        glUniform1i(glGetUniformLocation(id,"skyTransfer"),4);
        glUniform1i(glGetUniformLocation(id,"mistOpening"),10);
        glUniform1i(glGetUniformLocation(id,"facadeColor"),5);
        glUniform1i(glGetUniformLocation(id,"facadeDepth"),6);
    }
    ~Program(){glDeleteProgram(id);}
    void use() const {glUseProgram(id);}
};
void bind(int slot,GLuint tex,GLenum dim=GL_TEXTURE_2D){
    glActiveTexture(GL_TEXTURE0+slot);glBindTexture(dim,tex);
}
GLuint png(const char* filename,int channels,GLenum wrap){
    int w,h,c;
    auto pixels=stbi_load(filename,&w,&h,&c,channels);
    if(!pixels)throw std::runtime_error(std::string(filename)+" "+stbi_failure_reason());
    GLuint id;glGenTextures(1,&id);bind(0,id);
    glTexImage2D(GL_TEXTURE_2D,0,channels==1?GL_R8:GL_RGBA8,w,h,0,
                 channels==1?GL_RED:GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    glGenerateMipmap(GL_TEXTURE_2D);
    for(auto axis:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T})glTexParameteri(GL_TEXTURE_2D,axis,wrap);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    stbi_image_free(pixels);
    return id;
}
// Retain the original street-level texels when extending beyond both gates.
// Above the chimneys we only need to resolve the galleries of the two towers.
// Both light fields use the same nonuniform Y samples (see probe.glsl).
struct ProbeGrid {
    static constexpr int width=216,height=72,depth=432;
    static constexpr float xStep=58.f/192.f,yStep=14.f/48.f,zStep=112.f/352.f;
    static constexpr float topStep=.68f,lastLow=-1.f+47.5f*yStep;
    static float level(int i){return i<48?-1.f+(i+.5f)*yStep:lastLow+(i-47)*topStep;}
};
GLuint bakeLights(const std::vector<Light>& lights){
    constexpr int W=ProbeGrid::width,H=ProbeGrid::height,D=ProbeGrid::depth;
    constexpr float sx=ProbeGrid::xStep,sz=ProbeGrid::zStep;
    vec3 step(sx,ProbeGrid::yStep,sz),start=vec3(29.f+sx*(.5f-W),ProbeGrid::level(0),sz*(.5f-D*.5f));
    float heights[H];
    for(int i=0;i<H;i++)heights[i]=ProbeGrid::level(i);
    std::vector<vec4> field(W*H*D,vec4(0));
    for(auto& lamp:lights){
        float reach=lamp.size*5.9f;
        glm::ivec3 lo=glm::max(glm::ivec3(0),glm::ivec3((lamp.p-reach-start)/step));
        glm::ivec3 hi=glm::min(glm::ivec3(W-1,H-1,D-1),glm::ivec3((lamp.p+reach-start)/step)+1);
        lo.y=int(std::lower_bound(heights,heights+H,lamp.p.y-reach)-heights);
        hi.y=int(std::upper_bound(heights,heights+H,lamp.p.y+reach)-heights)-1;
        for(int z=lo.z;z<=hi.z;z++)for(int y=lo.y;y<=hi.y;y++)for(int x=lo.x;x<=hi.x;x++){
            vec3 d=vec3(start.x+x*sx,heights[y],start.z+z*sz)-lamp.p;
            float r2=glm::dot(d,d)/sq(lamp.size);
            if(r2>=34.f)continue;
            float power=1.69f*sq(1-r2/34.f)/(1+1.05f*r2);
            field[(z*H+y)*W+x]+=power*vec4(1.f,-d/std::sqrt(glm::dot(d,d)+.04f));
        }
    }
    GLuint tex;
    glGenTextures(1,&tex);bind(2,tex,GL_TEXTURE_3D);
    glTexImage3D(GL_TEXTURE_3D,0,GL_RGBA16F,W,H,D,0,GL_RGBA,GL_FLOAT,field.data());
    for(auto p:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T,GL_TEXTURE_WRAP_R})
        glTexParameteri(GL_TEXTURE_3D,p,GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    return tex;
}
// Ground proximity for the contact darkening under shop fronts, trees and moored boats.
GLuint bakeGround(const World& world){
    constexpr int W=704,H=1344;
    std::vector<vec4> field(W*H,vec4(0));
    auto draw=[&](const Obstacle& o,int channel){
        float r=glm::length(o.half)+2.1f;
        glm::ivec2 center=glm::ivec2(glm::round(o.center*10.f))+glm::ivec2(W/2,H/2);
        int size=int(ceilf(r*10));
        for(int y=std::max(0,center.y-size);y<std::min(H,center.y+size);y++)
        for(int x=std::max(0,center.x-size);x<std::min(W,center.x+size);x++){
            vec2 p=.1f*vec2(x-W/2+.5f,y-H/2+.5f)-o.center;
            vec2 q=glm::abs(vec2(o.c*p.x-o.s*p.y,o.s*p.x+o.c*p.y));
            if(channel==1)q.x+=.18f*sq(q.y/o.half.y);
            vec2 delta=q-o.half;
            float d=glm::length(glm::max(delta,vec2(0)))+std::min(0.f,std::max(delta.x,delta.y));
            float v=channel==1?1.f-glm::smoothstep(-.3f,.61f,d):
                .68f*expf(-std::max(0.f,d)*7.6f)+.32f*expf(-std::max(0.f,d)*1.47f);
            auto& cell=field[y*W+x][channel];
            cell=std::max(cell,v);
        }
    };
    for(auto& o:world.walls)draw(o,0);
    for(auto& b:world.barriers)if(b.bottom<lane+.24f&&b.top>lane+.18f)draw(b.area,0);
    for(auto& o:world.hulls)draw(o,1);
    // In the canal there are no interior light volumes. Reuse B for the
    // shelf and gravel depth, sampled from the collision bathymetry.
    for(int z=H/2-505;z<=H/2+505;++z)for(int x=W/2-38;x<W/2+38;++x){
        vec2 p=.1f*vec2(x-W/2+.5f,z-H/2+.5f);
        p=glm::clamp(p,vec2(-bank+.001f,-riverEnd+.001f),vec2(bank-.001f,riverEnd-.001f));
        field[z*W+x].z=glm::clamp(-waterBed(p)/2.5f,0.f,1.f);
    }
    // Store the diffuse window reach and ceiling in the unused channels.
    // A filtered lookup can serve both floors without a per-pixel loop
    // over stores. The front of every local shop points along its +Z.
    for(const auto& room:world.shelters){
        const auto& o=room.area;
        int r=int(std::ceil(glm::length(o.half)*10));
        int cx=W/2+int(roundf(o.center.x*10)),cz=H/2+int(roundf(o.center.y*10));
        for(int z=std::max(cz-r,0);z<=std::min(cz+r,H-1);z++)
        for(int x=std::max(cx-r,0);x<=std::min(cx+r,W-1);x++){
            vec2 p=.1f*vec2(x-W/2+.5f,z-H/2+.5f)-o.center;
            vec2 q(o.c*p.x-o.s*p.y,o.s*p.x+o.c*p.y);
            if(std::abs(q.x)>o.half.x||std::abs(q.y)>o.half.y)continue;
            float falloff=1.f/(1.f+.24f*sq(o.half.y-q.y)+.108f*sq(q.x));
            field[z*W+x].z=.44f+.56f*falloff;
            field[z*W+x].w=room.height/14.f;
        }
    }
    GLuint tex;
    glGenTextures(1,&tex);bind(10,tex);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,W,H,0,GL_RGBA,GL_FLOAT,field.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    return tex;
}
struct Target {
    GLuint id=0,color=0,normal=0,depth=0,motion=0;
    int w=0,h=0;
    enum Type { Shadow,Reflect,Scene,GlowBuffer,Resolve };
    Target(){glGenFramebuffers(1,&id);}
    ~Target(){clear();glDeleteFramebuffers(1,&id);}
    void clear(){
        for(GLuint t:{color,normal,depth,motion})if(t)glDeleteTextures(1,&t);
        color=normal=depth=motion=0;
    }
    void resize(int width,int height,Type type,bool needMotion=false){
        width=std::max(1,width);height=std::max(1,height);
        if(width==w&&height==h&&(!needMotion||motion))return;
        clear();w=width;h=height;use();
        auto add=[&](GLuint& tex,GLenum attach,GLenum format,int filter){
            bool isDepth=attach==GL_DEPTH_ATTACHMENT;
            glGenTextures(1,&tex);
            bind(0,tex);
            glTexImage2D(GL_TEXTURE_2D,0,format,w,h,0,isDepth?GL_DEPTH_COMPONENT:GL_RGBA,
                         isDepth?GL_UNSIGNED_INT:GL_FLOAT,nullptr);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,filter);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,filter);
            for(auto p:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T})
                glTexParameteri(GL_TEXTURE_2D,p,GL_CLAMP_TO_EDGE);
            glFramebufferTexture2D(GL_FRAMEBUFFER,attach,GL_TEXTURE_2D,tex,0);
        };
        if(type!=Shadow)add(color,GL_COLOR_ATTACHMENT0,type==Resolve?GL_RGBA8:GL_RGBA16F,GL_LINEAR);
        if(type==Scene){
            add(normal,GL_COLOR_ATTACHMENT1,GL_RGBA8,GL_NEAREST);
            if(needMotion)add(motion,GL_COLOR_ATTACHMENT2,GL_RG16F,GL_NEAREST);
            const GLenum outputs[]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1};
            glDrawBuffers(2,outputs);
        }
        if(type!=GlowBuffer&&type!=Resolve)
            add(depth,GL_DEPTH_ATTACHMENT,GL_DEPTH_COMPONENT24,type==Shadow?GL_LINEAR:GL_NEAREST);
        if(type==Shadow){glDrawBuffer(GL_NONE);glReadBuffer(GL_NONE);}
        if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error("Incomplete framebuffer");
    }
    void use() const {glBindFramebuffer(GL_FRAMEBUFFER,id);glViewport(0,0,w,h);}
};
void attr(GLuint index,int size,size_t stride,size_t offset,bool instanced=false){
    glEnableVertexAttribArray(index);
    glVertexAttribPointer(index,size,GL_FLOAT,GL_FALSE,GLsizei(stride),reinterpret_cast<const void*>(offset));
    if(instanced)glVertexAttribDivisor(index,1);
}
GLuint upload(GLenum target,const void* data,size_t bytes){
    GLuint id;glGenBuffers(1,&id);glBindBuffer(target,id);
    glBufferData(target,bytes,data,GL_STATIC_DRAW);
    return id;
}
struct Geometry {
    GLuint vbo,ebo;
    GLsizei count;
    Geometry(const Mesh& m){
        count=GLsizei(m.idx.size());
        vbo=upload(GL_ARRAY_BUFFER,m.v.data(),m.v.size()*sizeof(Vertex));
        ebo=upload(GL_ELEMENT_ARRAY_BUFFER,m.idx.data(),m.idx.size()*sizeof(uint32_t));
    }
    ~Geometry(){glDeleteBuffers(1,&vbo);glDeleteBuffers(1,&ebo);}
};
struct Frustum {
    const Occlusion* visibility=nullptr;
    std::array<vec4,6> planes;
    explicit Frustum(const mat4& vp,ReflectionRegion crop={}){
        auto m=glm::transpose(vp);
        vec2 lo=crop.lo*2.f-1.f,hi=crop.hi*2.f-1.f;
        planes={m[0]-lo.x*m[3],hi.x*m[3]-m[0],m[1]-lo.y*m[3],hi.y*m[3]-m[1],m[3]+m[2],m[3]-m[2]};
    }
    bool sees(vec3 center,vec3 extents)const{
        for(vec4 p:planes)
            if(glm::dot(vec3(p),center)+p.w+glm::dot(glm::abs(vec3(p)),extents)<0)return false;
        return !visibility||!visibility->hidden(center,extents);
    }
};
struct Batch {
    GLuint vao,instances,alternateVao=0,detailEbo=0;
    int count,n,kind,alternateCount=0;
    bool grouped=false;
    vec3 center,extents;
    Batch(const Geometry& g,const Mesh& m,const Instance* ptr,int size,int mode,const Geometry* alternate=nullptr,
          const std::vector<uint32_t>* proxy=nullptr){
        kind=mode;count=g.count;n=size;
        instances=upload(GL_ARRAY_BUFFER,ptr,n*sizeof(Instance));
        auto layout=[&](const Geometry& geometry,GLuint elements=0){
            GLuint id;
            glGenVertexArrays(1,&id);glBindVertexArray(id);
            glBindBuffer(GL_ARRAY_BUFFER,geometry.vbo);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,elements?elements:geometry.ebo);
            attr(0,3,sizeof(Vertex),offsetof(Vertex,p));attr(1,3,sizeof(Vertex),offsetof(Vertex,n));
            attr(2,2,sizeof(Vertex),offsetof(Vertex,uv));attr(3,4,sizeof(Vertex),offsetof(Vertex,tint));
            attr(9,3,sizeof(Vertex),offsetof(Vertex,hook));
            glBindBuffer(GL_ARRAY_BUFFER,instances);
            for(int i=0;i<4;i++)attr(4+i,4,sizeof(Instance),sizeof(vec4)*i,true);
            attr(8,4,sizeof(Instance),offsetof(Instance,tint),true);
            attr(10,4,sizeof(Instance),offsetof(Instance,hinge),true);
            return id;
        };
        vao=layout(g);
        if(alternate){alternateVao=layout(*alternate);alternateCount=alternate->count;}
        if(proxy&&!proxy->empty()){
            detailEbo=upload(GL_ARRAY_BUFFER,proxy->data(),proxy->size()*sizeof(uint32_t));
            alternateVao=layout(g,detailEbo);
            alternateCount=int(proxy->size());
        }
        vec3 lo(1e9),hi(-1e9);
        if(mode<0){
            for(auto& v:m.v){lo=glm::min(lo,v.p);hi=glm::max(hi,v.p);}
        }else{
            for(int i=0;i<size;i++){
                auto& t=ptr[i].model;
                vec3 e=glm::abs(vec3(t[0]))+glm::abs(vec3(t[1]))+glm::abs(vec3(t[2]));
                if(mode==Box)e*=.5f;
                lo=glm::min(lo,vec3(t[3])-e);hi=glm::max(hi,vec3(t[3])+e);
            }
        }
        center=(hi+lo)*.5f;extents=(hi-lo)*.5f+vec3(.45f);
    }
    ~Batch(){
        glDeleteVertexArrays(1,&vao);
        if(alternateVao)glDeleteVertexArrays(1,&alternateVao);
        if(detailEbo)glDeleteBuffers(1,&detailEbo);
        glDeleteBuffers(1,&instances);
    }
    size_t draw(bool useAlternate,int indexLimit=0)const{
        bool other=useAlternate&&alternateVao;
        int vertices=other?alternateCount:count;
        if(indexLimit>0)vertices=std::min(indexLimit,vertices);
        glBindVertexArray(other?alternateVao:vao);
        glDrawElementsInstanced(GL_TRIANGLES,vertices,GL_UNSIGNED_INT,nullptr,n);
        return size_t(vertices)*n/3;
    }
};

// Subdivide large town blocks into short runs. Adjacent visible runs
// are rejoined without changing the order of the original surfaces.
struct ShapeGroup {
    struct Row {vec3 center,extent; unsigned begin,end; float deviation; bool late,leafCore;};
    std::vector<Instance> source,visible;
    std::vector<Row> rows;
    bool available() const{return !rows.empty();}
    void add(int kind,const std::vector<Instance>& items,bool late){
        unsigned offset=unsigned(source.size());
        source.insert(source.end(),items.begin(),items.end());
        vec3 lo(1.e7f),hi(-1.e7f);
        unsigned begin=offset;
        float error=0;
        bool leafCore=kind==Crown;
        for(unsigned i=offset;i<source.size();++i){
            const auto& instance=source[i];
            auto& m=instance.model;
            vec3 center(m[3]);
            vec3 e=glm::abs(vec3(m[0]))+glm::abs(vec3(m[1]))+glm::abs(vec3(m[2]));
            if(kind==Box)e*=.5f;
            if(kind==Rod)e-=glm::abs(vec3(m[1]))*.5f;
            // Error bound for the silhouette of the lower-resolution
            // meridians, in metres. A rod's axis is unchanged at both LODs.
            if(kind==Rod||kind==Shade||kind==Ball||kind==Fruit){
                float r=std::max(glm::length(vec3(m[0])),glm::length(vec3(m[2])));
                if(kind!=Rod)r=std::max(r,glm::length(vec3(m[1])));
                float sag=kind==Rod?.135f:kind==Shade?.105f:kind==Fruit?.29f:.23f;
                error=std::max(error,r*sag);
            }
            if(kind==Fruit||kind==Crown)e*=1.12f;
            if(kind==BambooSpray||kind==FlowerHead)e*=1.20f;
            int material=int(instance.tint.w+.5f);
            int base=material%100;
            leafCore=leafCore&&(base==Leaves||base==Blossom||base==Willow||base==Foliage||base==Grass);
            float pad=material>=200?.34f:material>=100?.085f:.01f;
            if(instance.hinge.y==-2.f)pad+=2.72f;
            if(instance.hinge.y>0.f)
                pad+=.77f*(glm::distance(center,vec3(instance.hinge))+glm::length(e));
            if(material%100==Grass||material%100==Leaves||material%100==Blossom||
               material%100==Willow||material%100==Foliage||material%100==WaterPlant)pad+=.97f;
            e+=vec3(pad);
            lo=glm::min(lo,center-e);hi=glm::max(hi,center+e);
            unsigned n=i+1-begin;
            vec3 d=hi-lo;
            if(i+1<source.size()&&n<40&&(n<8||glm::dot(d,d)<32.f))continue;
            rows.push_back({.5f*(lo+hi),.5f*d,begin,i+1,error,late,leafCore});
            leafCore=kind==Crown;
            error=0;
            begin=i+1;lo=vec3(1.e7f);hi=vec3(-1.e7f);
        }
    }
    // Keep the static transforms resident when the driver supports it.
    // GL 4.1 drivers without ARB_base_instance pack the same visible
    // spans into one streamed instance buffer per primitive type instead.
    struct Command {GLuint count,instance;bool coarse;};
    using DrawCalls=void (GLAPIENTRY *)(GLenum,GLsizei,GLenum,const void*,GLsizei,GLuint);
    DrawCalls drawCalls=nullptr;
    std::vector<Command> commands;
    size_t triangles=0;
    void init(){
        if(glfwExtensionSupported("GL_ARB_base_instance"))
            drawCalls=reinterpret_cast<DrawCalls>(glfwGetProcAddress("glDrawElementsInstancedBaseInstance"));
        if(drawCalls){
            std::vector<Instance>().swap(source);
        }else visible.reserve(source.size());
        commands.reserve(rows.size());
    }
    size_t draw(Batch& b,const Frustum& view,bool secondary,int part,float floor,bool reuse,
                const vec4& clipDepth,float pixels,bool skipLeafCores){
        bool coarse=secondary&&b.alternateVao;
        bool simplify=!coarse&&pixels>0&&drawCalls&&b.alternateVao;
        vec3 depthAxis=glm::abs(vec3(clipDepth));
        if(!reuse){
            commands.clear();
            triangles=0;
            for(const auto& row:rows){
                // These closed shapes supply canopy cover to shadows and
                // distant mirrors. The photo fragment shader always discards
                // them from the direct view, which has individual leaves.
                if(skipLeafCores&&row.leafCore)continue;
                if((part==1&&row.late)||(part==2&&!row.late))continue;
                if(row.center.y+row.extent.y<floor||!view.sees(row.center,row.extent))continue;
                bool small=coarse;
                if(simplify){
                    float nearest=glm::dot(clipDepth,vec4(row.center,1.f))-glm::dot(depthAxis,row.extent);
                    small=nearest>pixels*row.deviation;
                }
                if(!commands.empty()&&commands.back().coarse==small&&
                   commands.back().instance+commands.back().count==row.begin)
                    commands.back().count+=row.end-row.begin;
                else commands.push_back({row.end-row.begin,row.begin,small});
                triangles+=(row.end-row.begin)*size_t(small?b.alternateCount:b.count)/3;
            }
        }
        if(!triangles)return 0;
        if(drawCalls){
            GLuint bound=0;
            for(auto& c:commands){
                GLuint vao=c.coarse?b.alternateVao:b.vao;
                if(bound!=vao){glBindVertexArray(vao);bound=vao;}
                drawCalls(GL_TRIANGLES,c.coarse?b.alternateCount:b.count,GL_UNSIGNED_INT,nullptr,c.count,c.instance);
            }
        }else{
            if(!reuse){
                visible.clear();
                for(const auto& cmd:commands)
                    visible.insert(visible.end(),source.data()+cmd.instance,source.data()+cmd.instance+cmd.count);
                glBindBuffer(GL_ARRAY_BUFFER,b.instances);
                glBufferData(GL_ARRAY_BUFFER,visible.size()*sizeof(Instance),visible.data(),GL_STREAM_DRAW);
                b.n=int(visible.size());
            }
            b.draw(secondary);
        }
        return triangles;
    }
};

// One VAO holds the whole ordered panel stream. Adjacent visible spans
// are merged, so a small visibility cell does not imply a GL call per cell.
struct PanelDraw {
    std::vector<PanelRange> ranges;
    std::vector<GLsizei> counts;
    std::vector<const void*> starts;
    size_t draw(const Batch& batch,const Frustum& frustum,bool reduced,float floor){
        counts.clear();starts.clear();
        reduced=reduced&&batch.alternateVao;
        size_t indices=0;
        int last=-1;
        for(const auto& part:ranges){
            if(part.center.y+part.extent.y<floor||!frustum.sees(part.center,part.extent))continue;
            const auto span=reduced?part.coarse:part.full;
            if(!span.count)continue;
            if(last==span.first)counts.back()+=span.count;
            else{
                starts.push_back(reinterpret_cast<const void*>(sizeof(uint32_t)*span.first));
                counts.push_back(span.count);
            }
            last=span.first+span.count;
            indices+=span.count;
        }
        if(indices){
            glBindVertexArray(reduced?batch.alternateVao:batch.vao);
            glMultiDrawElements(GL_TRIANGLES,counts.data(),GL_UNSIGNED_INT,starts.data(),GLsizei(counts.size()));
        }
        return indices/3;
    }
};

// Preserve the 6 m visibility cells and the distance fade in photo_leaf.vert.
// Compact only small instance records, leaving all vertex data on the GPU.
// Only the exact per-plant distance determines how many shoots can be
// visible. Plants with similar limits share one instanced draw.
struct SprigDraw {
    struct Cell {
        vec3 center,extent;
        std::vector<Instance> items;
    };
    std::vector<Cell> cells;
    std::array<std::vector<Instance>,5> tiers;

    void add(const std::vector<Instance>& items){
        std::map<std::pair<int,int>,std::vector<Instance>> bins;
        for(const auto& item:items){
            auto p=item.model[3];
            bins[{int(floorf(p.x/6)),int(floorf(p.z/6))}].push_back(item);
        }
        for(auto& entry:bins){
            auto& group=entry.second;
            vec3 lo(1e9f),hi(-1e9f);
            for(const auto& item:group){
                const auto& m=item.model;
                vec3 e=glm::abs(vec3(m[0]))+glm::abs(vec3(m[1]))+glm::abs(vec3(m[2]));
                lo=glm::min(lo,vec3(m[3])-e);hi=glm::max(hi,vec3(m[3])+e);
            }
            cells.push_back({.5f*(hi+lo),.5f*(hi-lo)+vec3(.45f),std::move(group)});
        }
    }
    size_t draw(const Batch& batch,const Frustum& frustum,vec3 eye,bool reflected,bool detailed,bool fast){
        std::array<int,5> limit{};
        for(auto& group:tiers)group.clear();
        for(const auto& cell:cells){
            if(!frustum.sees(cell.center,cell.extent))continue;
            if(reflected&&glm::distance(cell.center,eye)>42.f)continue;
            if(detailed){
                // Group by the individual plant, not the nearest point
                // of a whole cell. The shader keeps its continuous fade.
                for(const auto& item:cell.items){
                    const mat4& m=item.model;
                    vec3 center(m[3]);
                    // Enclose the expanded tips, petioles and wind motion.
                    vec3 half=1.684f*(glm::abs(vec3(m[0]))+glm::abs(vec3(m[1]))+glm::abs(vec3(m[2])))+vec3(.451f);
                    if(!frustum.sees(center,half))continue;
                    float range=glm::distance(center,eye);
                    float amount=(fast?15.f:22.f)-.64f*std::max(0.f,range-4.f);
                    int shoots=std::clamp(int(std::ceil(amount+.0001f)),5,21);
                    int tier=(shoots-5+3)/4;
                    tiers[tier].push_back(item);
                    limit[tier]=std::max(limit[tier],std::min(shoots*12*6,batch.alternateCount));
                }
            }else{
                auto& group=tiers.front();
                group.insert(group.end(),cell.items.begin(),cell.items.end());
                limit.front()=batch.count;
            }
        }
        glBindVertexArray(detailed?batch.alternateVao:batch.vao);
        glBindBuffer(GL_ARRAY_BUFFER,batch.instances);
        size_t triangles=0;
        for(size_t i=0;i<tiers.size();i++)if(limit[i]){
            const auto& group=tiers[i];
            glBufferData(GL_ARRAY_BUFFER,group.size()*sizeof(Instance),group.data(),GL_STREAM_DRAW);
            glDrawElementsInstanced(GL_TRIANGLES,limit[i],GL_UNSIGNED_INT,nullptr,GLsizei(group.size()));
            triangles+=size_t(limit[i])*group.size()/3;
        }
        return triangles;
    }
};

// OpenGL 4.1 transform feedback skins the figure once, before shadows.
// UVs and colours stay in the static geometry. Both VAOs read their
// positions and normals from a shared output stream on the GPU.
struct SkinStream {
    struct Posed {vec3 p,n;};
    static_assert(sizeof(Posed)==6*sizeof(float));
    Program program{"skin.vert",nullptr};
    GLuint sourceVao,input,output=0,older=0;
    const Batch& body;
    GLint joints,expression;
    GLsizei count;
    struct Extent {
        vec3 lo{1.e6f},hi{-1.e6f};
        void include(vec3 p){lo=glm::min(lo,p);hi=glm::max(hi,p);}
    };
    std::array<Extent,24> bounds;
    // Every skinned vertex is a convex combination of two joint images.
    // Enclose both in bind space so the CPU only needs to project the box
    // corners, with no readback of skinned vertices from the GPU.
    glm::ivec4 screenBounds(Traveler::Palette pose,const mat4& vp,int width,int height)const{
        vec2 low(1),high(-1);
        for(size_t i=0;i<bounds.size();i++){
            const auto& box=bounds[i];
            if(box.lo.x>box.hi.x)continue;
            auto& joint=pose.joints[i];
            joint[3].y+=heave;
            mat4 transform=vp*joint;
            for(float x:{box.lo.x,box.hi.x})for(float y:{box.lo.y,box.hi.y})for(float z:{box.lo.z,box.hi.z}){
                vec4 q=transform*vec4(x,y,z,1);
                if(q.w>0.f){
                    vec2 ndc=vec2(q)/q.w;
                    low=glm::min(low,ndc);high=glm::max(high,ndc);
                }else{
                    // Preserve any screen edge a straddling box might
                    // cross in front of the near plane.
                    for(int axis=0;axis<2;axis++){
                        if(q[axis]<=-q.w)low[axis]=-1;
                        if(q[axis]>= q.w)high[axis]=1;
                    }
                }
            }
        }
        // The largest local post filter samples contact shadows 37 px
        // from a silhouette. Leave room for the edge and ink filters too.
        vec2 size(width,height);
        vec2 lo=glm::clamp(glm::floor(size*(.5f+.5f*low))-48.f,vec2(0),size);
        vec2 hi=glm::clamp(glm::ceil(size*(.5f+.5f*high))+48.f,lo,size);
        return glm::ivec4(lo,hi-lo);
    }
    SkinStream(const Traveler& traveler,const Batch& batch):body(batch){
        joints=glGetUniformLocation(program.id,"joint[0]");
        expression=glGetUniformLocation(program.id,"expression");
        if(joints<0||expression<0||glGetUniformLocation(program.id,"joint[23]")<0)
            throw std::runtime_error("Incomplete skin palette");
        using V=Traveler::SkinVertex;
        auto rest=traveler.skinVertices();
        for(const auto& v:rest){
            auto include=[&](int index){
                bounds[index].include(v.position);
                bounds[index].include(v.position+v.shift);
            };
            if(v.weights.z<1)include(int(v.weights.x));
            if(v.weights.z>0)include(int(v.weights.y));
        }
        count=GLsizei(rest.size());
        glGenVertexArrays(1,&sourceVao);
        glBindVertexArray(sourceVao);
        input=upload(GL_ARRAY_BUFFER,rest.data(),rest.size()*sizeof(V));
        attr(0,3,sizeof(V),offsetof(V,position));
        attr(1,3,sizeof(V),offsetof(V,normal));
        attr(2,4,sizeof(V),offsetof(V,weights));
        attr(3,3,sizeof(V),offsetof(V,shift));
        attr(4,3,sizeof(V),offsetof(V,turn));
        for(GLuint* buf:{&output,&older}){
            glGenBuffers(1,buf);
            glBindBuffer(GL_ARRAY_BUFFER,*buf);
            glBufferData(GL_ARRAY_BUFFER,rest.size()*sizeof(Posed),nullptr,GL_DYNAMIC_COPY);
        }
        glBindVertexArray(0);
    }
    ~SkinStream(){
        glDeleteBuffers(1,&input);
        glDeleteBuffers(1,&output);
        glDeleteBuffers(1,&older);
        glDeleteVertexArrays(1,&sourceVao);
    }
    float heave=0;
    void apply(Traveler::Palette pose,bool motion,float deckMotion=0){
        heave=deckMotion;
        if(heave!=0)for(auto& joint:pose.joints)joint[3].y+=heave;
        std::swap(older,output);
        program.use();
        glUniformMatrix4fv(joints,GLsizei(pose.joints.size()),GL_FALSE,glm::value_ptr(pose.joints[0]));
        glUniform2fv(expression,1,glm::value_ptr(pose.expression));
        glBindVertexArray(sourceVao);
        glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER,0,output);
        glEnable(GL_RASTERIZER_DISCARD);
        glBeginTransformFeedback(GL_POINTS);
        glDrawArrays(GL_POINTS,0,count);
        glEndTransformFeedback();
        glDisable(GL_RASTERIZER_DISCARD);
        glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER,0,0);
        // Keep last frame's positions on the GPU. No second skinning pass
        // or CPU readback is needed to follow a moving boot or swinging arm.
        for(GLuint vao:{body.vao,body.alternateVao})if(vao){
            glBindVertexArray(vao);
            glBindBuffer(GL_ARRAY_BUFFER,output);
            attr(0,3,sizeof(Posed),offsetof(Posed,p));
            attr(1,3,sizeof(Posed),offsetof(Posed,n));
            if(vao==body.vao){
                glBindBuffer(GL_ARRAY_BUFFER,motion?older:output);
                attr(11,3,sizeof(Posed),offsetof(Posed,p));
            }
        }
        glBindVertexArray(0);
    }
    void validate(const Traveler& traveler)const{
        std::vector<Posed> actual(count);
        glBindBuffer(GL_COPY_READ_BUFFER,output);
        glGetBufferSubData(GL_COPY_READ_BUFFER,0,count*sizeof(Posed),actual.data());
        glBindBuffer(GL_COPY_READ_BUFFER,0);
        const auto& reference=traveler.mesh().v;
        if(reference.size()!=actual.size())throw std::runtime_error("Skin vertex count mismatch");
        for(size_t i=0;i<actual.size();i++){
            // Fused arithmetic and the placement of morph interpolation
            // need not be bit identical. Allow 0.05 mm at the town limits.
            if(!(glm::distance(actual[i].p,reference[i].p+up(heave))<.00005f&&
                 glm::distance(actual[i].n,reference[i].n)<.00008f))
                throw std::runtime_error("Skin output mismatch at vertex "+std::to_string(i));
        }
    }
};
struct alignas(16) FrameData {
    mat4 vp,inv,lightVP;
    vec4 camera,sun,moon,key,sky,horizon,ambient,sunlight,season,settings,params,extra,screen,climate,flow;
    glm::ivec4 modes;
    vec4 artParams,playerInfo,viewParams;
    mat4 actorVP;
    vec4 leftSole,rightSole,reflectParams;
    mat4 lampVP[2];
    vec4 lampInfo[2],lampWeights;
    Footprints::Data trail;
    vec4 vessel,stroke,chime;
    std::array<vec4,8> mountainLamps;
    vec4 sight{0},wingSight{0};
    WaterTrail::Data swimming;
    LightDrift riverLights{};
};
struct Palette {
    float hour;
    unsigned sky,horizon,ambient,key;
};
vec3 lerp(unsigned a,unsigned b,float t){return glm::mix(rgb(a),rgb(b),t);}

FrameData dataFor(const Camera& cam,const Clock& clock,const Options& opt,float time,int w,int h){
    FrameData f{};
    f.season=clock.weights();
    float seasonal=f.season.y-f.season.w;
    float hour=clock.hour,t=(hour-12)*PI/12;
    vec3 sun=glm::normalize(vec3(-.044f*sinf(t)+.52f*cosf(t),.89f*cosf(t)+seasonal*.145f,
                                  -.99f*sinf(t)+.095f*cosf(t)));
    sun=glm::mat3(turn(glm::radians(opt.sunAngle)))*sun;
    vec3 moon=glm::mat3(turn(glm::radians(opt.sunAngle)))*
        glm::normalize(vec3(.37f*sinf(t+.35f),.17f-.42f*cosf(t),-.94f));
    float day=glm::smoothstep(-.205f,.15f,sun.y);
    float warm=1-glm::smoothstep(.01f,.49f,std::abs(sun.y));
    float lamps=1-glm::smoothstep(-.12f,.28f,sun.y);
    vec3 key=glm::mix(moon,sun,glm::smoothstep(.2f,.45f,day));
    key.y=std::max(.16f,key.y);key=glm::normalize(key);
    constexpr Palette palette[]={
        {0,0x0b193c,0x527699,0x485889,0x6385b1},
        {4.6f,0x152551,0x706898,0x525888,0x718abb},
        {5.7f,0x5a6ea8,0xffb1a1,0x8181a3,0xffb089},
        {6.65f,0x77afd5,0xffe3b0,0xb5b9c2,0xffd29c},
        {9.5f,0x389bd4,0xfff5dc,0xb2c6d3,0xffebb9},
        {13,0x298ad2,0xdaf6f6,0xb6cbdc,0xfff2d2},
        {15.7f,0x439fd2,0xffefc2,0xbfbfcb,0xffda97},
        {17.35f,0x628fc5,0xffc27e,0xb8a4b8,0xffae60},
        {18.1f,0x575e9e,0xfb9079,0x897eaa,0xff9064},
        {18.9f,0x273d7c,0xb98294,0x626697,0x728acf},
        {20,0x10224e,0x55759e,0x4b5b8a,0x6288bc},
        {24,0x0b193c,0x527699,0x485889,0x6385b1}};
    float seasonHour=hour-seasonal*.66f*sinf(t);
    int i=0;
    while(i<10&&seasonHour>palette[i+1].hour)i++;
    auto a=palette[i],b=palette[i+1];
    float k=glm::smoothstep(a.hour,b.hour,seasonHour);
    vec3 zenith=lerp(a.sky,b.sky,k),horizon=lerp(a.horizon,b.horizon,k);
    vec3 ambient=lerp(a.ambient,b.ambient,k),direct=lerp(a.key,b.key,k);
    float sunMix=glm::smoothstep(.18f,.5f,day);
    direct*=glm::mix(.37f,.69f,sunMix)*(.25f+.75f*std::abs(sunMix*2-1));
    const Weather& air=opt.air;
    f.climate=vec4(air.cloud,air.rain,air.wet,air.mist);
    f.flow=vec4(air.direction(),air.drift);
    vec3 bank=glm::mix(rgb(0x202c47),rgb(0xa2becb),day);
    zenith=glm::mix(zenith,bank*.77f,air.cloud);
    horizon=glm::mix(horizon,bank*1.17f,air.cloud*.84f);
    ambient=glm::mix(ambient,glm::mix(rgb(0x475679),rgb(0xa5bace),day),air.cloud*.81f);
    direct*=1-.9f*air.cloud;
    lamps=std::min(1.f,lamps+.21f*air.rain);
    f.camera=vec4(cam.eye,time);f.sun=vec4(sun,day);f.moon=vec4(moon,lamps);
    f.key=vec4(key,warm);
    f.sky=vec4(glm::mix(zenith,horizon,.17f*f.season.w),opt.haze*(1+.51f*air.cloud+1.29f*air.rain));
    f.horizon=vec4(horizon,air.speed());
    f.ambient=vec4(ambient,opt.exposure);f.sunlight=vec4(direct,opt.bloom);
    const auto& art=opt.art[opt.style];
    f.settings={art.edges,opt.style==2?opt.inkTint:art.strength,opt.reflection?1.f:0.f,opt.shadow?1.f:0.f};
    f.params={.075f,244.f,hour,cam.fov};
    f.extra={opt.ao?1.f:0.f,0,0,0};
    f.screen={float(w),float(h),1.f/w,1.f/h};
    f.modes={opt.style,opt.debug,0,int(opt.quality)};
    f.artParams=opt.style==0?vec4(opt.skyFill,opt.aperture,opt.focus,0.f):
                             vec4(art.edges,art.strength,art.softness,art.depth);
    return f;
}
}

struct Renderer::Impl {
    Timing timing;
    PanelDraw panels;
    SprigDraw sprigs;
    std::array<ShapeGroup,ShapeCount> shapes;
    Occlusion occlusion,mirrorCover;
    Program scene{"scene.vert","scene.frag","FIXED_ART 1"},
        inkScene{"scene.vert","scene.frag","FIXED_ART 2"},
        inkSprigs{"scene.vert","scene.frag","FIXED_ART 2\n#define INK_SPRIG"},
        oilScene{"scene.vert","scene.frag","FIXED_ART 3"},
        shadow{"shadow.vert","shadow.frag"},actorDepth{"traveler.vert","shadow.frag","DEPTH_ONLY"},
        dapple{"shadow.vert","leaf_shadow.frag"},
        physical{"scene.vert","photo.frag"},photoMirror{"scene.vert","photo.frag","SMALL_REFLECTION"},
        photoActor{"traveler.vert","photo.frag","TRAVELER"},
        artActor{"traveler.vert","scene.frag","ACTOR_PASS"},
        photoSky{"screen.vert","photo_sky.frag"},
        photoLeaves{"photo_leaf.vert","photo_leaf.frag"},
        facade{"scene.vert","facade.frag"},
        photoRiver{"water.vert","photo_water.frag"},
        sky{"screen.vert","sky.frag"},water{"water.vert","water.frag"},
        sprites{"sprites.vert","sprites.frag"},blur{"screen.vert","blur.frag"},
        inkPass{"screen.vert","inkpass.frag"},post{"screen.vert","post.frag","FIXED_ART 0"},
        celPost{"screen.vert","post.frag","FIXED_ART 1"},
        inkPost{"screen.vert","post.frag","FIXED_ART 2"},
        oilPost{"screen.vert","post.frag","FIXED_ART 3"},
        temporal{"screen.vert","temporal.frag"},inkAA{"screen.vert","line_aa.frag"};
    Target main,mirror,puddle,pond,shadows[2],cover,glow[2],resolve,ink,facades;
    Program footfall{"screen.vert","destination.frag"};
    mat4 pickVP{1.f},pickInverse{1.f},markerVP{1.f};
    float markerEyeY=0;
    int windowWidth=0,windowHeight=0,previewOffset=0;
    const Target* finalImage=nullptr;
    bool inkFinish=false;
    Target history[2];
    mat4 previousVP{1};
    vec3 previousForward{};
    vec4 previousLean{};
    vec2 previousSleeves{1};
    vec3 eyeFit{1,0,0};
    bool previousBody=false;
    float previousHour=0;
    unsigned historySamples=0,stillFrames=0;
    int previousIndex=0;
    bool coverReady=false;
    Photometry photoData;
    GLuint skyVisibility=0;
    enum class Casters { All, Structures, First, Second };
    int activeShadow=0;
    bool shadowReady=false,shadowPending=false;
    vec3 shadowCenter{};
    FrameData completed{},staged{};
    static constexpr int slots=64;
    int stride=0,slot=slots;
    GLuint noise,lettering,paint,volume,groundAO,ubo,quad,points,lights,comparison;
    int nlights;
    size_t triangleCount=0;
    std::vector<std::unique_ptr<Geometry>> geo;
    std::vector<std::unique_ptr<Batch>> batches;
    size_t wallBatches=0;
    // Each pair of sliding leaves shares one instanced draw in the normal,
    // depth, shadow and reflection passes. No stream updates while at rest.
    struct DoorStream {
        const Door* door;
        Batch* batch;
        float progress;
        std::vector<Instance> posed;
        bool sync(){
            if(progress==door->progress)return false;
            progress=door->progress;
            door->pose(posed);
            glBindBuffer(GL_ARRAY_BUFFER,batch->instances);
            glBufferData(GL_ARRAY_BUFFER,posed.size()*sizeof(Instance),posed.data(),GL_STREAM_DRAW);
            return true;
        }
    };
    std::vector<DoorStream> sliding;
    CameraRig rig;
    const std::vector<Obstacle>& hulls;
    Traveler traveler{Traveler::Output::Palette};
    std::unique_ptr<SkinStream> skin;
    // Unskinned silk is sewn in world space. Alternate between two streams
    // so TAA can follow each tip and ribbon even while the frame folds.
    std::unique_ptr<Geometry> wingGeometry[2];
    std::unique_ptr<Batch> canopy[2];
    int wingSlot=0;
    bool wingVisible=false;
    void streamWing(const Mesh& m,bool history){
        if(m.idx.empty()||m.v.empty())return;
        if(!canopy[0]||wingGeometry[0]->count!=GLsizei(m.idx.size())){
            Instance marker{mat4(1),vec4(1,1,1,-1)};
            for(int i=0;i<2;++i){
                glBindVertexArray(quad);
                wingGeometry[i]=std::make_unique<Geometry>(m);
                canopy[i]=std::make_unique<Batch>(*wingGeometry[i],m,&marker,1,-2);
            }
            history=false;
        }else{
            wingSlot=1-wingSlot;
            glBindBuffer(GL_ARRAY_BUFFER,wingGeometry[wingSlot]->vbo);
            glBufferData(GL_ARRAY_BUFFER,m.v.size()*sizeof(Vertex),m.v.data(),GL_STREAM_DRAW);
        }
        glBindVertexArray(canopy[wingSlot]->vao);
        glBindBuffer(GL_ARRAY_BUFFER,wingGeometry[history?1-wingSlot:wingSlot]->vbo);
        attr(11,3,sizeof(Vertex),offsetof(Vertex,p));
        glBindVertexArray(quad);
        wingVisible=true;
    }
    std::unique_ptr<Geometry> bodyGeo;
    std::unique_ptr<Batch> body,canoe,oar;
    std::array<vec4,3> paddleWater{};
    const GLint photoBlade=glGetUniformLocation(photoRiver.id,"paddleWater[0]");
    const GLint paintBlade=glGetUniformLocation(water.id,"paddleWater[0]");
    Target bodyDepth;
    std::vector<Light> lampSources;
    const World& waterway;
    LightDrift riverLights{};
    float lightTime=-1;
    std::array<vec4,8> mountainLamps{};
    float lastPose=-1;
    bool landingPose=false;
    bool bodyVisible=false;
    float viewAlpha=0;
    Target behindActor;
    bool fading()const{return viewAlpha>0.f&&viewAlpha<1.f;}
    Footprints prints;
    WaterTrail wake;
    Impl(const World& w):occlusion(w),mirrorCover(w),rig(w),hulls(w.hulls),lampSources(w.lights),waterway(w){
        traveler.setWorld(&w);
        glGenVertexArrays(1,&quad);glBindVertexArray(quad);
        noise=png("assets/surface.png",4,GL_REPEAT);
        lettering=png("assets/brush.png",1,GL_CLAMP_TO_EDGE);
        glGenTextures(1,&paint);bind(14,paint);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,paintTileSize,paintTileSize,
                     0,GL_RGBA,GL_UNSIGNED_BYTE,paintTile().data());
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        // The wire cage controls the visible halo. The light reaching the
        // paving beneath a hanging lantern spreads farther than that halo.
        for(auto& source:lampSources)if(source.hook.y>0)source.size*=1.176f;
        // Only the sparse western lamps are above and outside the town
        // volume. Keep the existing resolution and evaluate these nearby
        // emitters directly instead of doubling the entire 3D texture.
        std::vector<Light> townLamps;
        size_t count=0;
        for(auto& lamp:lampSources){
            if(lamp.p.x<-35.f&&count<mountainLamps.size())
                mountainLamps[count++]=vec4(lamp.p,1.f/sq(lamp.size));
            else townLamps.push_back(lamp);
        }
        volume=bakeLights(townLamps);
        groundAO=bakeGround(w);
        glGenBuffers(1,&ubo);glBindBuffer(GL_UNIFORM_BUFFER,ubo);
        GLint alignment;
        glGetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT,&alignment);
        stride=(int(sizeof(FrameData))+alignment-1)/alignment*alignment;
        cover.resize(1776,2432,Target::Shadow);
        glGenSamplers(1,&comparison);
        glSamplerParameteri(comparison,GL_TEXTURE_COMPARE_MODE,GL_COMPARE_REF_TO_TEXTURE);
        glSamplerParameteri(comparison,GL_TEXTURE_COMPARE_FUNC,GL_LEQUAL);
        glSamplerParameteri(comparison,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glSamplerParameteri(comparison,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glSamplerParameteri(comparison,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glSamplerParameteri(comparison,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        for(auto& m:w.shapes)geo.push_back(std::make_unique<Geometry>(m));
        // The same alternate shells serve low-resolution secondary passes
        // and models below the projected error bound of the camera view.
        std::array<Geometry*,ShapeCount> alternate{};
        for(auto k:{Rod,Ball,Shade,Fruit}){
            auto m=roundedShape(k,k==Shade?10:6,k==Rod?1:k==Shade?6:3);
            geo.push_back(std::make_unique<Geometry>(m));
            alternate[k]=geo.back().get();
        }
        geo.push_back(std::make_unique<Geometry>(leafSpray()));
        alternate[Sprigs]=geo.back().get();
        Instance identity{mat4(1),vec4(1,1,1,0)};
        auto floating=[&](const Mesh& m){
            geo.push_back(std::make_unique<Geometry>(m));
            auto batch=std::make_unique<Batch>(*geo.back(),m,&identity,1,-1);
            // ELEMENT_ARRAY_BUFFER is VAO state. Leave the neutral VAO
            // bound before creating the next geometry's element buffer.
            glBindVertexArray(quad);
            return batch;
        };
        canoe=floating(canoeMesh());
        oar=floating(paddleMesh());
        bodyDepth.resize(1152,768,Target::Shadow);
        bodyGeo=std::make_unique<Geometry>(traveler.mesh());
        body=std::make_unique<Batch>(*bodyGeo,traveler.mesh(),&identity,1,-2,nullptr,&traveler.proxyIndices());
        skin=std::make_unique<SkinStream>(traveler,*body);
        {
            TownPanels town(w);
            glBindVertexArray(quad);
            geo.push_back(std::make_unique<Geometry>(town.mesh));
            batches.push_back(std::make_unique<Batch>(*geo.back(),town.mesh,&identity,1,-1,nullptr,&town.coarse));
            panels.ranges=std::move(town.ranges);
        }
        for(int k=0;k<ShapeCount;k++){
            for(const auto& entry:w.blocks){
                const auto& items=entry.second.items[k];
                if(items.empty())continue;
                if(k==Sprigs)sprigs.add(items);
                else{
                    bool late=k>Box||(unsigned(entry.first.first+entry.first.second)%4)==3;
                    shapes[k].add(k,items,late);
                }
            }
            if(shapes[k].available()){
                auto& models=shapes[k].source;
                batches.push_back(std::make_unique<Batch>(*geo[k],w.shapes[k],models.data(),int(models.size()),k,alternate[k]));
                batches.back()->grouped=true;
                shapes[k].init();
            }
            if(k==Box)for(const auto& d:w.doors){
                auto batch=std::make_unique<Batch>(*geo[k],w.shapes[k],d.leaves.data(),int(d.leaves.size()),k);
                batch->extents+=glm::abs(vec3(d.axis.x,0,d.axis.y))*(d.width*.5f+.05f);
                sliding.push_back({&d,batch.get(),0.f,{}});
                batches.push_back(std::move(batch));
            }
            if(k==Box)wallBatches=batches.size()-1;
            if(k==Sprigs&&!sprigs.cells.empty()){
                // The sprig stream is filled with visible instances per pass.
                batches.push_back(std::make_unique<Batch>(*geo[k],w.shapes[k],&identity,1,k,alternate[k]));
            }
        }
        glGenVertexArrays(1,&points);glBindVertexArray(points);
        nlights=int(w.lights.size());
        lights=upload(GL_ARRAY_BUFFER,w.lights.data(),w.lights.size()*sizeof(Light));
        attr(0,4,sizeof(Light),0,true);
        attr(1,3,sizeof(Light),offsetof(Light,hook),true);
        glBindVertexArray(0);
    }
    ~Impl(){
        for(GLuint tex:{noise,lettering,paint,volume,groundAO,skyVisibility})glDeleteTextures(1,&tex);
        glDeleteBuffers(1,&ubo);glDeleteBuffers(1,&lights);
        glDeleteVertexArrays(1,&quad);glDeleteVertexArrays(1,&points);
        glDeleteSamplers(1,&comparison);
    }
    void uniforms(FrameData& f,mat4 vp,int pass){
        f.vp=vp;f.inv=glm::inverse(vp);f.modes.z=pass;
        // Each draw pass gets its own aligned range. Avoid overwriting data
        // that earlier shadow or reflection draws may still be reading.
        glBindBuffer(GL_UNIFORM_BUFFER,ubo);
        if(slot==slots){
            glBufferData(GL_UNIFORM_BUFFER,stride*slots,nullptr,GL_STREAM_DRAW);
            slot=0;
        }
        GLintptr offset=stride*slot++;
        glBufferSubData(GL_UNIFORM_BUFFER,offset,sizeof(f),&f);
        glBindBufferRange(GL_UNIFORM_BUFFER,0,ubo,offset,sizeof(f));
    }
    void rect(Program& p){
        glBindVertexArray(quad);p.use();
        glDrawArrays(GL_TRIANGLES,0,3);
    }
    void drawSky(bool photo){
        // Only shade the sky where geometry did not already write depth.
        glDepthFunc(GL_LEQUAL);glDepthMask(GL_FALSE);
        rect(photo?photoSky:sky);
        glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);
    }
    void renderTown(const FrameData& f,int pass,Casters part=Casters::All,bool leafShadow=false,
                    ReflectionRegion crop={}){
        bool reflected=pass==2;
        bool reduced=f.modes.w<int(Quality::Native);
        auto& surface=f.modes.x==2?inkScene:f.modes.x==3?oilScene:
                      f.modes.x==1?scene:reflected&&reduced?photoMirror:physical;
        auto& p=pass==1||pass==4?shadow:pass==5?facade:surface;
        p.use();
        Frustum frustum(f.vp,crop);
        float floor=reflected?f.extra.y-.025f:-1.e6f;
        if(pass==0||pass==4||reflected){
            Occlusion& coverage=reflected?mirrorCover:occlusion;
            coverage.project(f.vp,floor);
            frustum.visibility=&coverage;
        }
        if(reflected)glFrontFace(GL_CW);
        int last=-10;
        bool secondary=(pass==1||reflected)&&reduced;
        bool smallerPanels=(reflected||pass==4)&&reduced;
        // Small rounded models in an aerial view can be hundreds of
        // triangles across a few pixels. Use the existing coarser shell
        // only when its estimated outline difference is subpixel.
        mat4 rows=glm::transpose(f.vp);
        float tolerance=reduced?.48f:.37f;
        // Use the stable lens focal length, independent of the subpixel
        // jitter and off-centre elevation of the current projection.
        float pixels=pass==0||reflected?f.screen.y/tanf(glm::radians(.5f*f.params.w))*
                     (reflected?.25f:.5f)/tolerance:0.f;
        bool scanLeaves=f.modes.x==0&&pass==0;
        // Only cast perforated leaf shadows into the live sunlight map.
        // The rain cover and sky bakes should use the open canopy cores.
        bool dappled=leafShadow&&f.modes.w!=int(Quality::Fast);
        bool inkLeaves=f.modes.x==2&&(pass==0||reflected);
        bool leafProgram=scanLeaves||dappled||inkLeaves;
        // The colour pass already has a depth prepass. In a mirror, draw
        // the solid walls first to reject hidden panels, rails and interior
        // details before evaluating their lighting. Keep the full geometry.
        size_t panelSlot=reflected?wallBatches:0;
        for(size_t i=0;i<batches.size();i++){
            auto& batch=batches[i<panelSlot?i+1:i==panelSlot?0:i];
            int k=batch->kind;
            if(pass==3&&k!=Ball&&k!=Shade&&k!=Crown)continue;
            if(pass==1&&((k==Sprigs&&!dappled)||k==Tuft))continue;
            if(part==Casters::Structures&&k>Box)continue;
            if(part==Casters::First&&k>Box)continue;
            if(part==Casters::Second&&(k<0||(k==Box&&!batch->grouped)))continue;
            if(k!=Sprigs&&!batch->grouped&&!frustum.sees(batch->center,batch->extents))continue;
            if(k!=last){
                // Panels, leaves and grass are visible on both sides.
                if(pass!=3){
                    if((k>=Box&&k<=Crown)||k==Fruit)glEnable(GL_CULL_FACE);
                    else glDisable(GL_CULL_FACE);
                }
                if(k==Sprigs&&dappled){
                    dapple.use();glUniform1i(dapple.kind,k);
                }else if(k==Sprigs&&inkLeaves){
                    inkSprigs.use();glUniform1i(inkSprigs.kind,k);
                }else if(k==Sprigs&&scanLeaves)photoLeaves.use();
                else{
                    if(last==Sprigs&&leafProgram)p.use();
                    glUniform1i(p.kind,k);
                }
                last=k;
            }
            size_t tris;
            if(k==-1)tris=panels.draw(*batch,frustum,smallerPanels,floor);
            else if(k==Sprigs)tris=sprigs.draw(*batch,frustum,vec3(f.camera),reflected,scanLeaves,f.modes.w==0);
            else if(batch->grouped){
                int section=part==Casters::First?1:part==Casters::Second?2:0;
                tris=shapes[k].draw(*batch,frustum,secondary,section,floor,pass==0&&k==Box,
                                    rows[3],pixels,scanLeaves&&k==Crown);
            }else tris=batch->draw(secondary);
            if(pass==0)triangleCount+=tris;
        }
        if(pass!=3)glDisable(GL_CULL_FACE);
        if(last==Sprigs&&leafProgram)p.use();
        // Dynamic props share the live shadow pass, never the baked
        // occlusion, facade or rain maps. Both meshes have two-sided panels.
        if((pass==0||reflected||pass==4||(pass==1&&leafShadow&&part!=Casters::Second))&&
           frustum.sees({f.vessel.x,.44f,f.vessel.y},{1.53f,1.04f,1.53f})){
            glUniform1i(p.kind,-1);
            auto tris=canoe->draw(false)+oar->draw(false);
            if(pass==0)triangleCount+=tris;
        }
        if(bodyVisible&&((pass==0&&viewAlpha>=1.f)||
           (reflected&&frustum.sees(vec3(f.playerInfo)+up(.93f),wingVisible?vec3(2.94f):vec3(.87f,1.14f,.87f)))))
            drawActor(f,pass);
        if(reflected)glFrontFace(GL_CCW);
    }
    void drawActor(const FrameData& f,int pass){
        bool reflected=pass==2;
        auto& actorProgram=f.modes.x==0?photoActor:artActor;
        actorProgram.use();
        int limit=pass==0&&f.viewParams.w>.5f?traveler.firstPersonIndices():0;
        if(limit)glUniform3fv(glGetUniformLocation(actorProgram.id,"eyeFit"),1,glm::value_ptr(eyeFit));
        // Untouched pixels need no clear: only the visible actor's
        // material tags are allowed to read this attachment in the resolve.
        const GLenum buffers[]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1,GL_COLOR_ATTACHMENT2};
        bool velocity=pass==0&&f.extra.w>.5f;
        if(velocity)glDrawBuffers(3,buffers);
        auto tris=body->draw(reflected,limit);
        if(wingVisible)tris+=canopy[wingSlot]->draw(false);
        if(velocity)glDrawBuffers(2,buffers);
        if(pass==0)triangleCount+=tris;
    }
    void drawNearActor(const FrameData& f){
        // Keep the unobstructed depth for clicks through a fading coat.
        glBindFramebuffer(GL_READ_FRAMEBUFFER,main.id);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,behindActor.id);
        glBlitFramebuffer(0,0,main.w,main.h,0,0,main.w,main.h,GL_DEPTH_BUFFER_BIT,GL_NEAREST);
        main.use();
        // Don't sample an attachment while drawing into it. Restore the
        // material and shadow bindings used by the normal opaque pass.
        bind(5,facades.color);bind(6,facades.depth);bind(7,0);
        bind(13,bodyDepth.depth);glBindSampler(13,comparison);
        glEnable(GL_DEPTH_TEST);
        glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
        actorDepth.use();
        body->draw(false);
        if(wingVisible)canopy[wingSlot]->draw(false);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glDepthFunc(GL_EQUAL);
        drawActor(f,0);
        glDepthFunc(GL_LESS);
        glDisable(GL_DEPTH_TEST);
        glBindSampler(13,0);
        bind(5,main.color);bind(6,main.normal);bind(7,main.depth);
    }
    void drawStreets(const FrameData& f){
        // Populate early Z with the continuous walls, roofs and ground before
        // evaluating expensive normals, shadows, glass and wet stone.
        glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
        // The tunic, fur and metalwork have many overlapping layers. Seed
        // their exact posed depth before lighting either the street or the
        // costume. A fading actor must still let the scenery show through.
        if(bodyVisible&&viewAlpha>=1.f&&f.viewParams.z>.5f){
            actorDepth.use();
            body->draw(false);
        }
        renderTown(f,4,Casters::Structures);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glDepthFunc(GL_LEQUAL);
        renderTown(f,0);
        glDepthFunc(GL_LESS);
    }
    void glows(bool weather,float rain=0,bool spray=false){
        glDepthMask(GL_FALSE);glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE);
        sprites.use();glUniform1i(sprites.weather,0);
        glBindVertexArray(points);glDrawArraysInstanced(GL_TRIANGLES,0,6,nlights);
        if(weather){
            glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
            glUniform1i(sprites.weather,1);glBindVertexArray(quad);
            glDrawArraysInstanced(GL_TRIANGLES,0,6,2100);
        }
        if(spray&&weather){
            glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
            glUniform1i(sprites.weather,3);glBindVertexArray(quad);
            glDrawArraysInstanced(GL_TRIANGLES,0,6,156);
        }
        if(rain>.001f){
            glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
            glUniform1i(sprites.weather,2);glBindVertexArray(quad);
            glDrawArraysInstanced(GL_TRIANGLES,0,6,int(16500*rain));
        }
        glDisable(GL_BLEND);glDepthMask(GL_TRUE);
    }
    void bakeFacades(FrameData f){
        // Image and depth of each opposite bank for parallax on the glazing.
        facades.use();
        glClearColor(0,0,0,0);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        f.camera.w=0;f.horizon.w=0;
        for(int i=0;i<2;i++){
            float side=i==0?-1.f:1.f;
            glViewport(0,i*facades.h/2,facades.w,facades.h/2);
            mat4 m(0.f);
            m[2][0]=1.f/54;m[1][1]=1.f/11;
            m[0][2]=-side/16.5f;
            m[3]={0,-9.f/11,6.52f/16.5f-1.f,1};
            glFrontFace(side>0?GL_CW:GL_CCW);
            uniforms(f,m,5);
            renderTown(f,5);
        }
        glFrontFace(GL_CCW);
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        bind(5,facades.color);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    }
    void bakeSky(FrameData snapshot){
        // Rasterize the actual roofs, arcades, towers and tree cores from
        // 24 sky directions. Reuse the same field in the camera and mirrors.
        constexpr int views=24,W=ProbeGrid::width,H=ProbeGrid::height,D=ProbeGrid::depth;
        constexpr int depthW=704,depthH=1216;
        std::array<vec2,views> slopes;
        Program integrate("screen.vert","sky_transfer.frag");
        GLuint fbo,slices;
        glGenFramebuffers(1,&fbo);
        glBindFramebuffer(GL_FRAMEBUFFER,fbo);
        glDrawBuffer(GL_NONE);glReadBuffer(GL_NONE);
        glGenTextures(1,&slices);
        bind(9,slices,GL_TEXTURE_2D_ARRAY);
        glTexImage3D(GL_TEXTURE_2D_ARRAY,0,GL_DEPTH_COMPONENT24,depthW,depthH,views,0,
                     GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
        glViewport(0,0,depthW,depthH);
        snapshot.camera.w=0;snapshot.horizon.w=0;
        snapshot.season=vec4(0,1,0,0);
        snapshot.modes.w=0;
        for(int i=0;i<views;i++){
            glFramebufferTextureLayer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,slices,0,i);
            if(i==0&&glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
                throw std::runtime_error("Sky direction buffer unavailable");
            glClear(GL_DEPTH_BUFFER_BIT);
            float a=2.39996323f*i;
            float y=1.f-.86f*(i+.5f)/views;
            auto s=vec2(cosf(a),sinf(a))*std::min(3.3f,std::sqrt(1-y*y)/y);
            slopes[i]=s;
            mat4 m(0.f);
            // Shear about the middle of the occupied height. Slanted views
            // have enough overscan for both the street and the sixth storey.
            vec2 scale=1.f/(vec2(37.f,69.f)+13.f*glm::abs(s));
            m[0][0]=scale.x;m[2][1]=scale.y;
            m[1]={-s.x*scale.x,-s.y*scale.y,-1.f/25,0};
            m[3]={12*s.x*scale.x,12*s.y*scale.y,17.f/25,1};
            // This XZ projection has its Y axis reversed relative to a top view.
            glFrontFace(GL_CW);
            uniforms(snapshot,m,1);
            renderTown(snapshot,1);
        }
        glFrontFace(GL_CCW);
        glFramebufferTextureLayer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,0,0,0);
        glGenTextures(1,&skyVisibility);
        bind(4,skyVisibility,GL_TEXTURE_3D);
        glTexImage3D(GL_TEXTURE_3D,0,GL_RGBA8_SNORM,W,D,H,0,GL_RGBA,GL_FLOAT,nullptr);
        for(auto p:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T,GL_TEXTURE_WRAP_R})
            glTexParameteri(GL_TEXTURE_3D,p,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_3D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glViewport(0,0,W,D);glDrawBuffer(GL_COLOR_ATTACHMENT0);
        glDisable(GL_DEPTH_TEST);glBindSampler(9,comparison);
        integrate.use();
        glUniform2fv(glGetUniformLocation(integrate.id,"slopes"),views,glm::value_ptr(slopes[0]));
        GLint y=glGetUniformLocation(integrate.id,"probeHeight");
        for(int i=0;i<H;i++){
            glFramebufferTextureLayer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,skyVisibility,0,i);
            if(i==0&&glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
                throw std::runtime_error("Skylight transfer volume unavailable");
            glUniform1f(y,ProbeGrid::level(i));
            rect(integrate);
        }
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        glDeleteFramebuffers(1,&fbo);
        glBindSampler(9,0);glDeleteTextures(1,&slices);
        glEnable(GL_DEPTH_TEST);
    }
    void castShadow(FrameData& snapshot,Target& target,Casters part){
        target.use();
        if(part!=Casters::Second){
            glClear(GL_DEPTH_BUFFER_BIT);
            mat4 view=glm::lookAt(vec3(snapshot.key)*107.f,vec3(0),up(1));
            float texels=target.w/64.f;
            vec3 q=glm::round(vec3(view*vec4(shadowCenter,1))*texels)/texels;
            snapshot.lightVP=glm::ortho(q.x-32,q.x+32,q.y-32,q.y+32,5.f,210.f)*view;
        }
        uniforms(snapshot,snapshot.lightVP,1);
        glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(1.36f,2.f);
        renderTown(snapshot,1,part,true);
        glDisable(GL_POLYGON_OFFSET_FILL);
    }
    void updateShadows(FrameData& f,const Options& opt,bool doorsMoved){
        if(!opt.shadow&&opt.debug!=3){
            shadowReady=shadowPending=false;
            return;
        }
        // Camera rotation cannot change a world-space shadow. Keep the light
        // projection stationary around the walker until the region needs to move.
        vec3 center(f.camera.x,std::max(4.f,f.camera.y-1.f),f.camera.z);
        float distance=glm::distance(center,shadowCenter);
        bool moved=distance>4.f;
        float elapsed=f.camera.w-completed.camera.w;
        float turn=glm::distance(vec3(f.key),vec3(completed.key));
        bool winterChanged=(f.season.w>.65f)!=(completed.season.w>.65f);
        // Reuse the same full-resolution, full-geometry two-part draw at
        // native quality, beginning a fresh map on every free frame. A fast
        // sun sweep or an edited scene must bypass the one-frame staging lag.
        bool native=opt.quality==Quality::Native;
        float interval=opt.quality==Quality::Fast?.125f:.075f;
        bool refresh=native?(elapsed>0||turn>.00001f):(elapsed>=interval||turn>.0013f);
        float windChange=glm::distance(vec2(f.flow)*f.horizon.w,vec2(completed.flow)*completed.horizon.w);
        bool jump=elapsed<0||elapsed>(native?.16f:.24f)||turn>(native?.0021f:.004f)
               ||windChange>.12f||winterChanged||doorsMoved
               ||(elapsed==0.f&&(turn>1e-5f||windChange>.001f));
        if(!shadowReady||distance>5.f||opt.debug==3||jump){
            if(!shadowReady||moved)shadowCenter=center;
            completed=f;
            castShadow(completed,shadows[activeShadow],Casters::All);
            shadowReady=true;shadowPending=false;
        }else if(shadowPending&&!moved){
            // Both halves use one frozen wind, sun and boat state. Publish only
            // the finished depth image together with the matrix that produced it.
            castShadow(staged,shadows[1-activeShadow],Casters::Second);
            activeShadow=1-activeShadow;
            completed=staged;shadowPending=false;
        }else if(moved||refresh||windChange>.025f){
            // A normal walking step across the 4 m boundary need not
            // render every caster in one frame. Large jumps still do.
            if(moved)shadowCenter=center;
            staged=f;
            castShadow(staged,shadows[1-activeShadow],Casters::First);
            shadowPending=true;
        }
        f.lightVP=completed.lightVP;
    }
    // Move the rendered skeleton and its shadows with the supporting
    // vessel. Waves do not alter the collision anchor or the camera.
    float deckMotion(const Camera& player,const FrameData& frame,const RowPose& canoePose)const{
        vec3 foot=player.feet();
        vec2 p{foot.x,foot.z};
        if(!player.traverse.perched||foot.y>1.91f||!inRiver(p))return 0;
        if(std::abs(canoeTop(player.boat,p,canoeSole)-foot.y)<.018f)
            return canoePose.hull[3].y;
        for(const auto& hull:hulls){
            vec2 d=p-hull.center;
            float z=std::abs(d.x*hull.s+d.y*hull.c);
            float x=std::abs(d.x*hull.c-d.y*hull.s);
            if(z>2.91f||x>.87f-.53f*sq(z/2.86f))continue;
            // Same local wave as the moored boats in animate.glsl.
            return (.021f+.011f*frame.horizon.w)*sinf(1.7f*frame.camera.w+.74f*p.x+.33f*p.y);
        }
        return 0;
    }
    void pose(const Camera& player,const Lens& lens,bool firstBody,float time,FrameData& f){
        const auto& b=player.boat;
        RowPose r=rowingPose(b,time);
        f.vessel=vec4(b.center,b.forward());
        f.stroke=vec4(b.speed,b.weight,b.drive,b.cycle);
        paddleWater={vec4(r.dip,b.drift),b.blade.eddies[0],b.blade.eddies[1]};
        driftLights(waterway,riverLights,b,lens.relocated?-1.f:time-lightTime);
        lightTime=time;
        f.riverLights=riverLights;
        auto stream=[](Batch& batch,mat4 transform){
            Instance item{transform,vec4(1,1,1,0)};
            glBindBuffer(GL_ARRAY_BUFFER,batch.instances);
            glBufferData(GL_ARRAY_BUFFER,sizeof(item),&item,GL_STREAM_DRAW);
        };
        stream(*canoe,r.hull);
        stream(*oar,r.oar);
        const vec3 feet=player.feet();
        bool onFoot=!player.fly&&!player.tour;
        bool first=onFoot&&!player.following();
        // The arm can tuck against a wall without taking the actor out
        // of the world. Keep the pose, prints, shadows and mirror alive.
        bodyVisible=player.following()||(first&&firstBody);
        float previousAlpha=viewAlpha;
        viewAlpha=player.following()?lens.actorOpacity:1.f;
        f.playerInfo=vec4(feet,bodyVisible?1.f:0.f);
        f.viewParams=vec4(viewAlpha,std::abs(viewAlpha-previousAlpha),player.following()?1.f:0.f,first?1.f:0.f);
        bool previousWing=wingVisible;
        wingVisible=false;
        // A free look while stepping ashore must not spin both planted
        // boots to the view direction when the rowing solver hands off.
        bool landed=landingPose&&first&&!b.seated()&&!lens.relocated;
        landingPose=onFoot&&b.state==Canoe::Landing&&b.seated();
        if(!onFoot){lastPose=-1;return;}
        traveler.setWind(vec2(f.flow)*f.horizon.w);
        if(b.seated()){
            prints.clear();
            lastPose=-1;
            if(!bodyVisible)return;
            traveler.row(r.seat,b.yaw,r.left,r.right,r.reach,r.lean,time,b.pier,b.weight,b.beginBody);
            auto contact=traveler.soles();
            f.leftSole=vec4(contact[0],0.f);
            f.rightSole=vec4(contact[1],0.f);
            f.playerInfo=vec4(glm::mix(b.pier,r.seat-up(.27f),b.weight),f.playerInfo.w);
            if(first){
                // Transfer from the walking stance to the seat before
                // picking up the paddle. Neither the hands at their grips
                // nor the soles at the foot brace can follow the collar.
                float seat=glm::smoothstep(.05f,paddleAtRest,b.weight);
                f.viewParams.x=f.viewParams.y=1.f-seat;
                float edge=glm::mix(f.playerInfo.y,r.seat.y+.035f,seat);
                eyeFit={1.f,traveler.boatSetback(lens.view,edge),edge};
            }
            skin->apply(traveler.palette(),previousBody);
            return;
        }
        float heading=first?player.yaw:player.bodyYaw;
        // A perspective change invalidates the image history, not the gait.
        float dt=time-lastPose;
        if(lastPose<0||lens.relocated||dt<0){
            traveler.reset(feet,landed?player.bodyYaw:heading);
            prints.clear();
            dt=0;
        }
        if(player.traverse.controlling()||player.traverse.perched||player.traverse.spring){
            traveler.traversal(player,dt);
            if(bodyVisible)streamWing(traveler.wing(),previousWing&&previousBody&&!lens.cut);
        }else if(dt>0||landed)traveler.update(feet,heading,dt,first);
        lastPose=time;
        if(!bodyVisible){prints.clear();return;}
        if(first){
            vec2 room=traveler.firstPersonLean();
            f.viewParams.x=room.x;
            f.viewParams.y=room.y;
        }
        float heave=deckMotion(player,f,r);
        f.playerInfo.y+=heave;
        eyeFit=vec3(traveler.firstPersonFit(),f.playerInfo.y);
        auto soles=traveler.soles();
        for(auto& sole:soles)sole.y+=heave;
        int count=prints.sample(f.trail,traveler.boots(),dt,f.climate.z,f.season.w,
                                player.traverse.controlling()||player.traverse.spring||heave!=0,player.traverse.impact);
        f.leftSole=vec4(soles[0],float(count));
        f.rightSole=vec4(soles[1],0.f);
        skin->apply(traveler.palette(),previousBody,heave);
    }
    void characterShadow(FrameData& f){
        // Keep animated feet out of the amortised town shadow atlas.
        f.lampWeights=vec4(0.f);
        if(!bodyVisible||f.settings.w<.5f)return;
        float extent=wingVisible?2.93f:1.42f;
        f.lampWeights.z=extent*2.f;
        vec3 pivot=vec3(f.playerInfo)+up(wingVisible?1.36f:.91f*travelerScale);
        mat4 view=glm::lookAt(pivot+vec3(f.key)*5.f,pivot,up(1));
        f.actorVP=glm::ortho(-extent,extent,-extent,extent,.05f,14.f)*view;
        bodyDepth.use();glClear(GL_DEPTH_BUFFER_BIT);
        glViewport(0,0,768,768);
        uniforms(f,f.actorVP,1);
        glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(1.4f,2.f);
        actorDepth.use();
        body->draw(f.modes.w!=int(Quality::Native));
        if(wingVisible)canopy[wingSlot]->draw(false);
        if(f.moon.w>.015f&&f.modes.w!=int(Quality::Fast)){
            // Select the two strongest nearby lamps. The third is a soft
            // cutoff, so lights cannot swap abruptly at the midpoint.
            struct Source {float score=0;vec3 p{};float radius=0;};
            Source top[3]{};
            for(auto& lamp:lampSources){
                vec3 p=lamp.p;
                if(lamp.hook.y==-2.f){
                    for(auto d:f.riverLights)if(vec2(d)==vec2(p.x,p.z)){
                        p.x+=d.z;p.z+=d.w;
                        break;
                    }
                    p.y+=(.021f+.011f*f.horizon.w)*sinf(1.7f*f.camera.w+.74f*p.x+.33f*p.z);
                }
                if(p.y<=pivot.y-.24f)continue;
                vec3 delta=p-pivot;
                float rr=glm::dot(delta,delta)/sq(lamp.size);
                if(rr>=34.f)continue;
                if(lamp.hook.y>0){
                    // Match the pendulum in swing() in frame.glsl.
                    float wave=f.camera.w*2.41f+(lamp.hook.x*f.flow.x+lamp.hook.z*f.flow.y)*.56f;
                    float a=f.horizon.w*(.044f+.069f*sinf(wave)+.024f*cosf(wave*1.51f));
                    float len=lamp.hook.y-p.y;
                    p+=vec3(f.flow.x*sinf(a),1.f-cosf(a),f.flow.y*sinf(a))*len;
                }
                float score=1.69f*sq(1.f-rr/34.f)/(1.f+1.05f*rr);
                score*=glm::smoothstep(.85f,1.35f,glm::distance(p,pivot));
                score*=glm::smoothstep(-.24f,.26f,p.y-pivot.y);
                Source item{score,p,lamp.size};
                for(auto& s:top)if(item.score>s.score)std::swap(item,s);
            }
            for(int i=0;i<2;i++){
                auto& light=top[i];
                float contrast=glm::smoothstep(0.f,.39f*light.score+.002f,light.score-top[2].score);
                float weight=contrast*glm::smoothstep(.008f,.055f,light.score);
                if(weight<.001f)continue;
                vec3 forward=glm::normalize(pivot-light.p);
                float sine=std::min(.949f,(wingVisible?2.62f:1.14f)/glm::distance(pivot,light.p));
                mat4 view=glm::lookAt(light.p,pivot,std::abs(forward.y)<.958f?up(1):dz(1));
                f.lampVP[i]=glm::perspective(2.f*asinf(sine),1.f,.074f,13.f)*view;
                f.lampInfo[i]=vec4(light.p,light.radius);
                f.lampWeights[i]=weight;
                glViewport(768,i*384,384,384);
                uniforms(f,f.lampVP[i],1);
                body->draw(true);
                if(wingVisible)canopy[wingSlot]->draw(false);
            }
        }
        glDisable(GL_POLYGON_OFFSET_FILL);
    }
    // Centre the existing view in the unobscured part of the screen.
    // Cropping at presentation leaves the lens, velocity and TAA history
    // untouched. The same image can still be saved at full frame.
    void present(int offset,bool sourceBound=false){
        if(!finalImage)return;
        int w=windowWidth,h=windowHeight;
        // After drawing the image it is already bound for reading. Only
        // F12 needs to restore it after a previous presentation.
        glBindFramebuffer(inkFinish?GL_FRAMEBUFFER:GL_DRAW_FRAMEBUFFER,0);
        if(offset){
            glEnable(GL_SCISSOR_TEST);
            glScissor(w-offset,0,offset,h);
            const GLfloat deep[]={.04f,.09f,.1f,1.f};
            glClearBufferfv(GL_COLOR,0,deep);
            glDisable(GL_SCISSOR_TEST);
        }
        if(inkFinish){
            glViewport(-offset,0,w,h);
            bind(5,finalImage->color);rect(inkAA);
            glBindVertexArray(0);glUseProgram(0);
        }else{
            if(!sourceBound)glBindFramebuffer(GL_READ_FRAMEBUFFER,finalImage->id);
            glBlitFramebuffer(0,0,finalImage->w,finalImage->h,-offset,0,w-offset,h,GL_COLOR_BUFFER_BIT,GL_LINEAR);
            glBindFramebuffer(GL_READ_FRAMEBUFFER,0);
        }
        glViewport(0,0,w,h);
    }
    void draw(const Camera& player,const Clock& clock,const Options& opt,float time,int outWidth,int outHeight,
              int offset){
        previewOffset=std::clamp(offset,0,outWidth/2);
        timing.mark(Timing::Start);
        triangleCount=0;
        bool doorsMoved=false;
        for(auto& door:sliding)doorsMoved|=door.sync();
        bool fast=opt.quality==Quality::Fast,native=opt.quality==Quality::Native;
        // Scale the expensive 3D passes only. The HUD always uses the display's pixels.
        float budget=fast?1152.f*648.f:1600.f*900.f;
        float scale=native?1.f:std::min(1.f,std::sqrt(budget/(float(outWidth)*outHeight)));
        int width=std::max(1,int(std::round(scale*outWidth)));
        int height=std::max(1,int(std::round(scale*outHeight)));
        bool intermediate=width!=outWidth||height!=outHeight||previewOffset>0;
        float aspect=float(outWidth)/outHeight;
        Lens lens=rig.evaluate(player,opt,time,aspect);
        if(lens.relocated)shadowReady=shadowPending=false;
        const Camera& cam=lens.view;
        FrameData f=dataFor(cam,clock,opt,time,width,height);
        f.chime=bellRotation(time,opt);
        f.mountainLamps=mountainLamps;
        wake.sample(f.swimming,player,time,lens.relocated);
        pose(player,lens,opt.firstBody,time,f);
        mat4 projection=lens.projection(aspect,f.params.x,f.params.y);
        const mat4 view=glm::lookAt(cam.eye,cam.eye+cam.forward(),up(1));
        const mat4 stableVP=projection*view;
        bool antialias=opt.temporal&&!fast&&opt.style==0&&opt.debug==0;
        if(!antialias||lens.cut||width!=history[0].w||height!=history[0].h||
           glm::dot(cam.forward(),previousForward)<.92f||std::abs(clock.hour-previousHour)>.23f)
            historySamples=0;
        vec2 samplePhase(0);
        if(antialias){
            // Symmetric pairs. The raster view is displaced by -samplePhase,
            // while the camera, motion and resolved image stay at pixel centres.
            constexpr vec2 pattern[]={{1,-3},{-1,3},{3,1},{-3,-1},{-3,1},{3,-1},{-1,-3},{1,3}};
            samplePhase=pattern[historySamples%8]*.125f;
            projection[2][0]+=2.f*samplePhase.x/width;
            projection[2][1]+=2.f*samplePhase.y/height;
            f.extra.w=1;
            for(auto& buffer:history)buffer.resize(width,height,Target::GlowBuffer);
        }
        mat4 vp=projection*view;
        // Water projects a finite reflected ray. Once the camera rises
        // well above the eaves the same wave bends a much smaller screen
        // region. Keep one margin for both the crop and the lookup.
        float elevation=glm::smoothstep(12.f,42.f,cam.eye.y);
        vec2 warp=glm::mix(vec2(.145f,.213f),vec2(.059f,.094f),elevation);
        if(opt.style==0&&elevation>0.f){
            // The water shader projects a 7.5 m reflected segment. The
            // same surface tilt has less screen displacement when seen
            // from the summit. Keep the texture border and lookup linked.
            vec3 nearest=glm::clamp(cam.eye,vec3(-3.72f,0,-51.f),vec3(3.72f,0,51.f));
            float distance=glm::distance(nearest,cam.eye);
            float bend=1.35f*projection[1][1]/std::max(1.f,distance);
            vec2 spread=bend*vec2(1.f/aspect,1.f);
            warp=glm::mix(warp,glm::min(warp,spread),elevation);
        }
        occlusion.project(vp,-1.e6f);
        auto canal=ReflectionRegion::project(vp,vec3(0),{3.72f,51.f},warp);
        if(opt.debug!=5)canal=occlusion.river(cam.eye,canal,warp);
        const bool river=canal.visible();
        // A thin slab around road level catches irregular paving and sills.
        // The plane closest to the eye encloses the more distant plane.
        ReflectionRegion street;
        if(std::abs(cam.eye.y-lane)>.065f)
            street=ReflectionRegion::project(vp,up(lane+(cam.eye.y>lane?.06f:-.06f)),{38,65},vec2(.085f));
        bool wetReflection=opt.reflection&&!fast&&opt.air.wet>.001f&&street.visible();
        const vec3 garden(15.33f,1.277f,-6.45f);
        const auto pool=ReflectionRegion::project(vp,garden,{1.62f,2.62f},vec2(.046f));
        bool pondVisible=opt.reflection&&!fast&&pool.visible()&&cam.eye.x>7.1f&&
                         cam.eye.y>garden.y&&glm::distance(cam.eye,garden)<16.f;
        f.reflectParams=vec4(warp,.085f,pondVisible?1.f:0.f);
        int shadowSize=native?3072:fast?1536:2048;
        if(shadows[0].w!=shadowSize){
            shadowReady=shadowPending=false;activeShadow=0;
            shadows[0].resize(shadowSize,shadowSize,Target::Shadow);
            shadows[1].resize(shadowSize,shadowSize,Target::Shadow);
        }
        int divider=fast?3:2;
        mirror.resize(width/divider,height/divider,Target::Reflect);
        if(!fast)puddle.resize(width/(native?3:4),height/(native?3:4),Target::Reflect);
        if(pondVisible)pond.resize(width/divider,height/divider,Target::Reflect);
        main.resize(width,height,Target::Scene,antialias);
        if(fading())behindActor.resize(width,height,Target::Shadow);
        for(auto& b:glow)b.resize(width/4,height/4,Target::GlowBuffer);
        bool paintInk=opt.style==2&&opt.debug==0;
        if(!coverReady)facades.resize(2048,1024,Target::Reflect);
        if(paintInk)ink.resize((width+1)/2,(height+1)/2,Target::GlowBuffer);
        if(intermediate||antialias||paintInk)resolve.resize(width,height,Target::Resolve);
        bind(0,noise);bind(1,lettering);bind(2,volume,GL_TEXTURE_3D);
        bind(10,groundAO);
        glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
        glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);

        // Top-down height buffer blocks precipitation underneath eaves and bridges.
        if(!coverReady){
            bakeSky(f);
            bakeFacades(f);
            cover.use();
            mat4 top=glm::ortho(-68.f,28.f,-66.5f,66.5f,1.f,73.f)*glm::lookAt(up(65),vec3(0),dz(-1));
            glClear(GL_DEPTH_BUFFER_BIT);
            uniforms(f,top,1);renderTown(f,1);coverReady=true;
        }
        bind(11,cover.depth);
        bind(4,skyVisibility,GL_TEXTURE_3D);
        if(opt.style==0){
            bind(5,facades.color);bind(6,facades.depth);
            photoData.bind();
        }else bind(14,paint);
        timing.mark(Timing::Prepare);
        updateShadows(f,opt,doorsMoved);
        characterShadow(f);
        bind(13,bodyDepth.depth);glBindSampler(13,comparison);
        const auto& sunMap=shadows[activeShadow];
        bind(3,sunMap.depth);glBindSampler(3,comparison);
        timing.mark(Timing::ShadowMaps);
        auto reflect=[&](Target& target,float plane,ReflectionRegion region){
            target.use();
            auto sc=region.pixels(target.w,target.h);
            glEnable(GL_SCISSOR_TEST);glScissor(sc.x,sc.y,sc.z,sc.w);
            vec2 size(target.w,target.h);
            ReflectionRegion crop{vec2(sc.x,sc.y)/size,vec2(sc.x+sc.z,sc.y+sc.w)/size};
            f.extra.y=plane;
            f.camera.y=2*plane-cam.eye.y;
            uniforms(f,vp*translate(up(plane*2))*glm::scale(mat4(1),vec3(1,-1,1)),2);
            glClear(GL_DEPTH_BUFFER_BIT);
            glEnable(GL_CLIP_DISTANCE0);renderTown(f,2,Casters::All,false,crop);glDisable(GL_CLIP_DISTANCE0);
            drawSky(opt.style==0);
            glows(false);
            glDisable(GL_SCISSOR_TEST);
        };
        bind(12,0);bind(7,0);
        if(opt.debug==5)reflect(mirror,0,{});
        else if(opt.reflection&&river)reflect(mirror,0,canal);
        if(wetReflection)reflect(puddle,lane,street);
        if(pondVisible)reflect(pond,garden.y,pool);
        timing.mark(Timing::Reflections);
        f.extra.y=0;
        f.extra.z=wetReflection?1.f:0.f;
        bind(12,wetReflection?puddle.color:0);
        bind(7,pondVisible?pond.color:0);
        main.use();
        f.camera.y=cam.eye.y;
        // Screen-space footprint for leaves between the camera and the
        // traveler. Keep it out of reflection, transfer and shadow passes.
        if(player.following()&&viewAlpha>0&&!player.inspecting){
            vec4 target=stableVP*vec4(vec3(f.playerInfo)+up(.86f+.24f*player.traverse.wing),1.f);
            if(target.w>.75f){
                vec2 pixel=(.5f*vec2(target)/target.w+.5f)*vec2(width,height);
                float meters=2.f*target.w/(height*projection[1][1]);
                f.sight=vec4(pixel,meters,target.w+.24f);
                if(wingVisible){
                    vec4 span=stableVP*vec4(vec3(f.playerInfo)+up(2.19f),1.f);
                    if(span.w>.62f){
                        vec2 center=(.5f*vec2(span)/span.w+.5f)*vec2(width,height);
                        float canopy=glm::smoothstep(.08f,.97f,player.traverse.wing);
                        f.wingSight=vec4(center,canopy,span.w+.49f);
                    }
                }
            }
        }
        uniforms(f,vp,0);
        glClear(GL_DEPTH_BUFFER_BIT);
        // Keep submerged hands and boots visible without copying the depth
        // buffer or drawing another scene. Only actor pixels below the
        // surface can leave a transmission mask in this attachment.
        bool transmitting=river&&bodyVisible&&f.swimming.water.y>.001f&&f.swimming.water.x<.01f;
        if(transmitting){
            const GLfloat opaque[]={0.f,0.f,0.f,1.f};
            glClearBufferfv(GL_COLOR,0,opaque);
        }
        if(antialias&&bodyVisible){
            photoActor.use();
            mat4 prior=previousBody&&historySamples?previousVP:mat4(0.f);
            glUniformMatrix4fv(glGetUniformLocation(photoActor.id,"priorCamera"),1,GL_FALSE,glm::value_ptr(prior));
            glUniform4fv(glGetUniformLocation(photoActor.id,"priorLean"),1,glm::value_ptr(previousLean));
            glUniform2fv(glGetUniformLocation(photoActor.id,"samplePhase"),1,glm::value_ptr(samplePhase));
            vec2 right=glm::normalize(vec2(f.inv[0].x,f.inv[0].z));
            glUniform2fv(glGetUniformLocation(photoActor.id,"priorSleeves"),1,glm::value_ptr(previousSleeves));
            previousLean={-right.y,right.x,eyeFit.z,eyeFit.y};
            previousSleeves=vec2(f.viewParams);
        }
        previousBody=antialias&&bodyVisible;
        // Keep the exact matrices used to write depth, including the
        // temporal offset and the off-axis third-person camera.
        pickVP=vp;pickInverse=f.inv;
        markerVP=stableVP;markerEyeY=cam.eye.y;
        windowWidth=outWidth;windowHeight=outHeight;
        drawStreets(f);
        if(opt.outline){
            uniforms(f,vp,3);
            glEnable(GL_CULL_FACE);glCullFace(GL_FRONT);
            renderTown(f,3);
            glDisable(GL_CULL_FACE);glCullFace(GL_BACK);
            uniforms(f,vp,0);
        }
        bind(4,mirror.color);
        timing.mark(Timing::Opaque);
        if(river){
            glBindVertexArray(quad);
            auto& riverPass=opt.style==0?photoRiver:water;
            riverPass.use();
            glUniform4fv(opt.style==0?photoBlade:paintBlade,3,glm::value_ptr(paddleWater[0]));
            if(transmitting){
                glEnablei(GL_BLEND,0);
                glBlendFuncSeparate(GL_DST_ALPHA,GL_ONE_MINUS_DST_ALPHA,GL_ONE,GL_ZERO);
            }
            glDrawArrays(GL_TRIANGLE_STRIP,0,4);
            if(transmitting)glDisablei(GL_BLEND,0);
        }
        drawSky(opt.style==0);
        glDrawBuffer(GL_COLOR_ATTACHMENT0);
        glows(opt.particles,opt.air.rain,player.traverse.spray>.07f||player.traverse.inWater());
        glBindSampler(13,0);
        const GLenum outputs[]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1};
        glDrawBuffers(2,outputs);
        glDisable(GL_DEPTH_TEST);
        timing.mark(Timing::Sprites);
        bind(5,main.color);
        blur.use();
        for(int i=0;i<3;i++){
            glow[i%2].use();
            if(i>0)bind(8,glow[1-i%2].color);
            glUniform1i(blur.axis,i);rect(blur);
        }
        timing.mark(Timing::Glow);
        bind(6,main.normal);bind(7,main.depth);bind(8,glow[0].color);bind(9,sunMap.depth);
        auto finish=[&](){
            if(paintInk){
                ink.use();
                rect(inkPass);
                bind(13,ink.color);
            }
            if(intermediate||antialias||paintInk)resolve.use();
            else {glBindFramebuffer(GL_FRAMEBUFFER,0);glViewport(0,0,width,height);}
        };
        auto& effect=opt.style==0?post:opt.style==1?celPost:opt.style==2?inkPost:oilPost;
        finish();
        timing.mark(Timing::Ink);
        if(opt.air.mist>.0001f)bind(10,skyVisibility,GL_TEXTURE_3D);
        rect(effect);
        if(fading()){
            // Blend the two finished views. Hair and armour occlude one
            // another normally, and ink outlines, haze and depth of field
            // leave with their subject. Reuse the scene, lights and bloom.
            drawNearActor(f);
            finish();
            // Light shafts can reach well outside the silhouette when
            // looking at the sun. The wing is a separate unskinned mesh.
            vec4 sun=vp*vec4(vec3(f.sun),0);
            bool shafts=f.sun.w>=.14f&&f.sun.y>=.01f&&sun.w>0&&
                        std::max(std::abs(sun.x),std::abs(sun.y))<1.12f*sun.w;
            if(!wingVisible&&!shafts){
                auto crop=skin->screenBounds(traveler.palette(),vp,width,height);
                glEnable(GL_SCISSOR_TEST);
                glScissor(crop.x,crop.y,crop.z,crop.w);
            }
            glEnable(GL_BLEND);
            glBlendColor(0,0,0,viewAlpha);
            glBlendFuncSeparate(GL_CONSTANT_ALPHA,GL_ONE_MINUS_CONSTANT_ALPHA,GL_ZERO,GL_ONE);
            rect(effect);
            glDisable(GL_BLEND);
            glDisable(GL_SCISSOR_TEST);
        }
        if(antialias){
            bind(5,resolve.color);
            bind(13,history[previousIndex].color);
            previousIndex=1-previousIndex;
            history[previousIndex].use();
            bind(11,main.motion);
            temporal.use();
            bool fixed=stableVP==previousVP;
            // Compose once, in double precision. Subtracting two separately
            // reconstructed world positions loses subpixel accuracy at range.
            mat4 historyClip=fixed||!historySamples?mat4(1):
                mat4(glm::dmat4(previousVP)*glm::inverse(glm::dmat4(stableVP)));
            glUniformMatrix4fv(glGetUniformLocation(temporal.id,"historyClip"),1,GL_FALSE,
                               glm::value_ptr(historyClip));
            glUniform2fv(glGetUniformLocation(temporal.id,"samplePhase"),1,glm::value_ptr(samplePhase));
            glUniform1i(glGetUniformLocation(temporal.id,"fixedCamera"),fixed);
            // Several reprojected frames of a fast turn are less useful
            // than two samples at rest. Rebuild coverage over the first
            // stationary cycle without restarting the subpixel sequence.
            stillFrames=fixed&&historySamples?std::min(128u,stillFrames+1):0;
            unsigned useful=fixed?std::min(historySamples,stillFrames+1):historySamples;
            float keep=float(useful)/float(useful+1);
            glUniform1f(glGetUniformLocation(temporal.id,"retained"),keep);
            rect(temporal);
            historySamples=historySamples==1023?64:historySamples+1;
            previousVP=stableVP;previousHour=clock.hour;previousForward=cam.forward();
        }
        finalImage=antialias?&history[previousIndex]:(intermediate||paintInk?&resolve:nullptr);
        inkFinish=paintInk;
        present(previewOffset,true);
        glBindVertexArray(0);glUseProgram(0);
        timing.mark(Timing::Finish);
    }
};
Renderer::Renderer(const World& w):impl(std::make_unique<Impl>(w)){}
Renderer::~Renderer()=default;
void Renderer::profile(bool active){impl->timing.enable(active);}
void Renderer::draw(const Camera& c,const Clock& t,const Options& o,float s,int w,int h,int offset){
    impl->draw(c,t,o,s,w,h,offset);
}
void Renderer::captureScene(const std::string& path){
    auto& r=*impl;
    if(r.previewOffset)r.present(0);
    try{capture(path,r.windowWidth,r.windowHeight);}
    catch(...){
        if(r.previewOffset)r.present(r.previewOffset);
        throw;
    }
    if(r.previewOffset)r.present(r.previewOffset);
}
size_t Renderer::triangles() const{return impl->triangleCount;}
bool Renderer::groundHit(vec2 cursor,vec3& hit) const{
    const auto& src=impl->fading()?impl->behindActor:impl->main;
    if(!impl->windowWidth||!(cursor.x>=0&&cursor.y>=0&&cursor.x<1&&cursor.y<1))return false;
    int x=int(cursor.x*src.w),y=src.h-1-int(cursor.y*src.h);
    float depth=1.f;
    // Only on a new mouse command. No readback while walking or hovering.
    GLint previous=0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&previous);
    glBindFramebuffer(GL_READ_FRAMEBUFFER,src.id);
    glReadPixels(x,y,1,1,GL_DEPTH_COMPONENT,GL_FLOAT,&depth);
    glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(previous));
    if(!(depth>0.f&&depth<1.f))return false;
    vec4 ndc((x+.5f)*2/src.w-1,(y+.5f)*2/src.h-1,depth*2-1,1);
    vec4 world=impl->pickInverse*ndc;
    if(!(world.w>0.f))return false;
    hit=vec3(world)/world.w;
    return true;
}
vec2 Renderer::project(vec3 world) const{
    vec4 clip=impl->pickVP*vec4(world,1);
    if(clip.w<=0)return vec2(-1);
    return vec2(.5f)+vec2(clip)*vec2(.5f,-.5f)/clip.w;
}
void Renderer::destination(vec3 goal,float time) const{
    // A small screen-space decal conforms to paving and the actual treads.
    // Crop its draw to the projection of the decal volume.
    auto& r=*impl;
    if(!r.windowWidth)return;
    vec4 anchor=r.markerVP*vec4(goal,1.f);
    if(anchor.w<=.075f)return;
    float grazing=1.f-glm::smoothstep(.16f,.34f,std::abs(r.markerEyeY-goal.y)/anchor.w);
    float beacon=std::max(grazing,glm::smoothstep(7.f,12.f,anchor.w))*glm::smoothstep(.5f,1.5f,anchor.w);
    vec2 center=vec2(anchor)/anchor.w;
    vec2 lo(1),hi(-1);
    if(beacon>0){
        vec2 pad=std::max(1.f,r.main.h/900.f)/vec2(r.main.w,r.main.h);
        lo=center-vec2(32,6)*pad;hi=center+vec2(32,100)*pad;
    }
    for(float x:{-.49f,.49f})for(float y:{-.24f,.24f})for(float z:{-.49f,.49f}){
        vec4 p=r.pickVP*vec4(goal+vec3(x,y,z),1.f);
        if(p.w<.01f){lo=vec2(-1);hi=vec2(1);continue;}
        lo=glm::min(lo,vec2(p)/p.w);hi=glm::max(hi,vec2(p)/p.w);
    }
    auto pixel=[&](vec2 p){
        return (.5f+.5f*glm::clamp(p,vec2(-1),vec2(1)))*vec2(r.windowWidth,r.windowHeight);
    };
    lo=glm::floor(pixel(lo));hi=glm::ceil(pixel(hi));
    if(lo.x>=hi.x||lo.y>=hi.y)return;
    glEnable(GL_SCISSOR_TEST);glScissor(int(lo.x),int(lo.y),int(hi.x-lo.x),int(hi.y-lo.y));
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    auto& program=r.footfall;
    bind(6,r.main.normal);bind(7,r.main.depth);
    program.use();
    glUniformMatrix4fv(glGetUniformLocation(program.id,"unproject"),1,GL_FALSE,glm::value_ptr(r.pickInverse));
    glUniform4f(glGetUniformLocation(program.id,"destination"),goal.x,goal.y,goal.z,time);
    glUniform4f(glGetUniformLocation(program.id,"anchor"),.5f+.5f*center.x,.5f+.5f*center.y,anchor.w,beacon);
    r.rect(program);
    glDisable(GL_BLEND);glDisable(GL_SCISSOR_TEST);
    glBindVertexArray(0);glUseProgram(0);
}
void Renderer::checkSkinning()const{
    if(!impl->bodyVisible)throw std::runtime_error("Cannot check hidden skin");
    impl->skin->validate(impl->traveler);
}
std::vector<unsigned char> Renderer::surfaceTags()const{
    const auto& target=impl->main;
    std::vector<unsigned char> rgba(size_t(target.w)*target.h*4);
    glBindFramebuffer(GL_READ_FRAMEBUFFER,target.id);
    glReadBuffer(GL_COLOR_ATTACHMENT1);
    glReadPixels(0,0,target.w,target.h,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    glBindFramebuffer(GL_READ_FRAMEBUFFER,0);
    for(size_t i=0;i<rgba.size()/4;i++)rgba[i]=rgba[4*i+3];
    rgba.resize(rgba.size()/4);
    return rgba;
}
void Renderer::capture(const std::string& path,int w,int h){
    std::vector<unsigned char> pixels(size_t(w)*h*3);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadBuffer(GL_BACK);
    glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
    stbi_flip_vertically_on_write(1);
    auto folder=std::filesystem::u8path(path).parent_path();
    if(!folder.empty())std::filesystem::create_directories(folder);
    if(!stbi_write_png(path.c_str(),w,h,3,pixels.data(),w*3))throw std::runtime_error("Cannot write "+path);
}
}


