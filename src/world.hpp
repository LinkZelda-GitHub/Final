#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <array>
#include <vector>
#include <random>
#include <string>
#include <cstdint>
#include <map>

namespace zh {
using glm::vec2;
using glm::vec3;
using glm::vec4;
using glm::mat4;
constexpr float PI = 3.14159265f;
constexpr float bank = 3.65f, lane = 1.0f;
constexpr std::array<float,3> bridges{-28,0,27};
constexpr float reach = 5.5f;
constexpr std::array<float,4> docks{-39.f,-16.f,9.8f,32.f};
inline float sq(float x) { return x*x; }
inline vec3 rgb(unsigned h) { return vec3(h>>16,(h>>8)&255,h&255)/255.f; }
inline vec3 up(float y) { return {0,y,0}; }
inline vec3 dx(float x) { return {x,0,0}; }
inline vec3 dz(float z) { return {0,0,z}; }
inline vec3 radial(float a) { return {cosf(a),0,sinf(a)}; }
inline mat4 translate(vec3 p) {return glm::translate(mat4(1),p);}
inline mat4 turn(float a) {return glm::rotate(mat4(1),a,up(1));}

// Surface identifiers are shared with shaders/materials.glsl.
enum Surface { Solid, Plaster, Wood, Tile, Paving, Bricks, Window, Lantern, Leaves,
    Blossom, Willow, Grass, Sign, Rock, Cloth, Lacquer, Gold, Hill, Pine, Glow,
    WaterPlant, Trim, Petal, Bamboo, Bark, Blind, Foliage, Satin, Pool,
    ActorCloth=29, ActorSkin=30, ActorHair=31, ActorLeather=32,
    ActorPlate=33, ActorBoot=34, ActorFur=35, ActorBone=36,
    ArtGlass=40, BlueBrick=41, Metal=42, SilkFringe=43, Porcelain=44, Peel=45, Wicker=46,
    Canopy=47, Tablet=48 };
enum Shape { Box, Rod, Ball, Shade, Crown, Sprigs, Tuft, Fruit, BambooSpray, FlowerHead, ShapeCount };

struct Vertex {
    vec3 p, n;
    vec2 uv;
    vec4 tint;
    vec3 hook{};
};
struct Instance {
    mat4 model;
    vec4 tint;
    // Pivot in world space, plus the index of the printed emblem on a shade.
    vec4 hinge{};
};
// Negative entries select geometric prints. The other numbers are cells
// in the calligraphy atlas made by tools/make_assets.cpp.
enum LanternPrint { PlumSpray=-3, RiverWaves=-2, PlainPaper=-1,
                    FortuneMark=6, MoonMark=7, LotusMark=11 };
struct Mesh {
    std::vector<Vertex> v;
    std::vector<uint32_t> idx;
    void tri(Vertex a,Vertex b,Vertex c);
    void quad(Vertex a,Vertex b,Vertex c,Vertex d);
};
Mesh roundedShape(Shape kind,int nx,int ny);
struct Block {
    Mesh mesh;
    std::array<std::vector<Instance>,ShapeCount> items;
};
struct Obstacle {
    vec2 center, half;
    float c,s;
    bool contains(vec2 p,float padding) const;
};
// Heights and distances are metres. All registered geometry is in world
// coordinates, even when the builder used a rotated shop or pavilion frame.
struct Deck {
    Obstacle area;
    float height;
    const char* label;
};
struct Barrier {
    Obstacle area;
    float bottom,top;
};
struct StairRun {
    vec3 lower;
    vec2 forward;
    float width,run,rise;  // Full width, tread depth, height of one riser.
    int count;
    const char* label;
    vec2 local(vec2 p) const;
    float height(float along,bool smooth) const;
};
struct Door {
    vec3 sill;
    vec2 axis; // Unit local X. The facade faces (-axis.y,axis.x).
    float width,height;
    const char* label;
    bool opening=false;
    float progress=0;
    std::vector<Instance> leaves; // Closed transforms, left leaf first.
    float offset() const;
    vec2 local(vec2 p) const;
    Obstacle leaf(int side) const;
    bool occupied(vec3 feet) const;
    void pose(std::vector<Instance>& out) const;
};
struct Light {
    vec3 p;
    float size;
    vec3 hook{};
};

struct World {
    std::map<std::pair<int,int>,Block> blocks;
    std::array<Mesh,ShapeCount> shapes;
    std::vector<Obstacle> walls;
    std::vector<Light> lights;
    std::vector<Obstacle> hulls;
    std::vector<Deck> decks,shelters;
    std::vector<Barrier> barriers;
    std::vector<StairRun> steps;
    std::vector<Door> doors;
    std::mt19937 gen{928105};
    int motion=0;
    vec3 hook{};
    mat4 frame{1};
    vec3 pos(vec3 p) const {return vec3(frame*vec4(p,1));}
    float rnd(float l=0,float h=1) {return l + (h-l) * float(gen()>>8)/16777216.f;}
    Block& block(vec3 p);
    void add(Shape kind,mat4 m,vec3 col,Surface surf,int print=0);
    void box(vec3 center,vec3 size,vec3 col,Surface surf=Solid,float angle=0);
    void oval(vec3 center,vec3 radii,vec3 col,Surface surf=Solid,float angle=0,Shape shape=Ball);
    void beam(vec3 a,vec3 b,float r,vec3 col,Surface mat=Wood,bool square=false);
    void branch(vec3 a,vec3 b,float ra,float rb,vec3 col,Surface mat=Bark,int sides=7);
    void panel(vec3 a,vec3 b,vec3 c,vec3 d,vec3 col,Surface mat,vec2 uv={1,1},vec2 offset={0,0});
    void wall(vec3 p,float x,float z,float angle=0);
    void light(vec3 p,float size);
    void lantern(vec3 hook,float s=1,bool yellow=false,int print=FortuneMark);
    void sign(vec3 p,vec2 size,int id,vec3 col,float angle=0);
    void roof(vec3 base,float halfWidth,float halfDepth,float height,float hip,float curl);
    void house(vec3 front,float width,float depth,float angle,int style,bool rear=false);
    void pagoda(vec3 base,int floors,float scale,bool pavilion=false);
    void bridge(float z);
    void boat(vec3 pos,float angle,bool covered);
    void parasol(vec3 p,float r,int style);
    void stall(vec3 p,float angle);
    void vase(vec3 p,float size,bool withPlant);
    void flower(vec3 p,float radius,vec3 hue,bool lotus=false);
    void lilyPad(vec3 p,float radius,float angle,vec3 hue);
    void tree(vec3 p,float h,int variant);
    void garden();
    void hills();
    void landscape();
    void details();
    void waterGate(float z);
    void moonGate(vec3 p,float yaw);
    void courtyard();
    void makeShapes();
    void build(const std::string& model = {});
    void modelAt(const std::string& file,vec3 base,float height,float angle);
    void deck(vec3 surfaceCenter,float width,float depth,const char* label);
    void barrier(vec3 center,vec3 size);
    void shelter(vec3 ceiling,float width,float depth);
    void stairs(vec3 lower,vec3 upper,float width,int count,const char* label,Surface finish=Wood);
    void door(vec3 sill,float width,float height,vec3 wood,const char* label);
    void riverLanding(bool theatre);
    int nearbyDoor(vec3 feet) const;
    bool toggleDoor(vec3 feet);
    void tickDoors(float dt,vec3 feet);
    const StairRun* stepAt(vec2 p,float referenceY) const;
    bool onSteps(vec2 p,float y) const {return stepAt(p,y)!=nullptr;}
    float footing(vec2 p,float referenceY) const;
    float floorAt(vec2 p,float referenceY) const;
    const char* place(vec3 feet) const;
    bool walkable(vec2 p) const;
    bool canStand(vec2 p,float height) const;
    vec3 landing(vec2 p,float referenceY) const;
    vec2 nearestPath(vec2 p) const;
};
// Scoped local coordinates for facades, props, boats and pavilion stories.
struct Frame {
    World& world;
    mat4 previous;
    Frame(World& w,vec3 p,float yaw=0):world(w),previous(w.frame){world.frame=previous*translate(p)*turn(yaw);}
    ~Frame(){world.frame=previous;}
};
float bridgeHeight(float x,float z);
float bridgeWidth(float z);
float ground(vec2 p);
struct View {
    vec3 eye;
    float yaw, pitch;
    bool fly;
    const char* name;
};
extern const std::array<View,9> views;
constexpr int startView=1;
constexpr float eyeHeight=1.82f;
constexpr float defaultFov=74.f, minFov=55.f, maxFov=82.f;
constexpr float followDefault=3.10f,followMin=1.8f,followMax=5.2f;
constexpr float pitchLimit=82.f;
constexpr float portraitDefault=1.79f,portraitMin=.99f,portraitMax=4.29f;
struct Camera {
    // The walking eye always belongs to the player. The render camera is derived
    // from this anchor, never used for collision, navigation or map coordinates.
    vec3 eye{};
    float yaw=0, pitch=0, fov=defaultFov, tourTime=0;
    float bodyYaw=0,followDistance=followDefault;
    bool thirdPerson=false;
    bool inspecting=false;
    float inspectYaw=0,inspectPitch=0,inspectDistance=portraitDefault;
    bool fly=false,tour=false;
    unsigned relocation=0; // Explicit cuts can return to a spot only a single step away.
    vec3 forward() const;
    vec3 feet()const{return eye-up(eyeHeight);}
    bool following()const{return (thirdPerson||inspecting)&&!fly&&!tour;}
    void inspect();
    void perspective(const World& w,bool third);
    void jump(int i);
    void toggleTour(const World& world);
    void toggleFlight(const World& world);
    void move(const World& world,vec3 input,float distance);
    void cruise(float dt);
    const char* location() const;
};
struct Clock {
    float hour=17.35f, daySeconds=480.f, season=0, seasonTarget=0;
    bool running=true, cycle=true;
    int daysPerSeason=1,daysElapsed=0;
    void choose(int index);
    void tick(float dt);
    vec4 weights() const;
};
struct Weather {
    int mode=0;
    static constexpr int count=6;
    float cloud=0,rain=0,wet=0,wind=1.f,angle=21.f;
    float mist=0,mistTarget=0;
    vec2 drift{0};
    void choose(int index,bool instant=false);
    void tick(float dt);
    vec2 direction() const;
    float speed() const {return wind*(1.f+.84f*rain);}
};
enum class Quality { Fast, Balanced, Native };
struct ArtControls {
    float edges=.56f,strength=.74f,softness=.60f,depth=.65f;
};
struct Options {
    Weather air;
    Quality quality=Quality::Balanced;
    int style=0, debug=0;
    float sunAngle=14.f,haze=1.f,bloom=.84f,exposure=1.f;
    std::array<ArtControls,4> art{};
    float inkTint=.80f;
    // Offscreen detail framing. Zero leaves the interactive lens untouched.
    float detailHeight=0.f,detailDistance=0.f;
    float skyFill=1.f,aperture=0.f,focus=3.1f;
    bool temporal=true;
    bool firstBody=true;
    bool shadow=true, reflection=true, particles=true, outline=false, ao=true;
};
}

