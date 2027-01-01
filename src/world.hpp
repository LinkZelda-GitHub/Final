#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <array>
#include <vector>
#include <random>
#include <string>
#include <cstdint>
#include <map>
#include <optional>

namespace zh {
using glm::vec2;
using glm::vec3;
using glm::vec4;
using glm::mat4;
constexpr float PI = 3.14159265f;
constexpr float bank = 3.65f, lane = 1.0f;
// Walk, fall and glide share the same limits. The rendered slopes continue
// beyond the edge, including on the far side of both pagodas.
inline constexpr vec2 sceneMin{-58.f,-65.f},sceneMax{30.f,65.f};
inline vec2 sceneClamp(vec2 p){return glm::clamp(p,sceneMin,sceneMax);}
inline bool sceneInside(vec2 p){
    return p.x>=sceneMin.x&&p.x<=sceneMax.x&&p.y>=sceneMin.y&&p.y<=sceneMax.y;
}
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
    Canopy=47, Tablet=48, Spring=49, Crag=50, Hillside=51 };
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
    float height=2.48f; // Visible height for a legacy street obstacle.
    bool contains(vec2 p,float padding) const;
};
// Heights and distances are metres. All registered geometry is in world
// coordinates, even when the builder used a rotated shop or pavilion frame.
struct Deck {
    Obstacle area;
    float height;
    const char* label;
    bool passBelow=false;
};
struct Barrier {
    Obstacle area;
    float bottom,top;
};
// Barycentric height from a triangle of the roof or terrain mesh.
struct RoofFacet {
    vec2 a,u,v;
    vec3 y;
    float inverse;
    float at(vec2 p,float tolerance=.00004f) const;
};
struct StairBlock {
    Obstacle area;
    float bottom,top,level; // Physical faces and the smooth standing height.
};
struct StairRun {
    vec3 lower;
    vec2 forward;
    float width,run,rise;  // Full width, tread depth, height of one riser.
    int count;
    const char* label;
    enum Construction { Dock, Solid, Timber } build=Dock;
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

// The geometry is fixed after construction. Query a little farther than the
// reach of a shoe or sleeve, so the same grid supports the camera anchor,
// navigation, ground contacts and limb constraints. Store indices instead of
// pointers to allow copying a world or appending objects in test scenes.
template<class T> struct Neighbors {
    const std::vector<T>& all;
    const std::vector<unsigned>* indices;
    struct Iterator {
        const Neighbors& list;
        size_t i;
        const T& operator*() const {return list.all[list.indices?(*list.indices)[i]:i];}
        void operator++(){++i;}
        bool operator!=(const Iterator& b) const {return i!=b.i;}
    };
    Iterator begin() const {return {*this,0};}
    Iterator end() const {return {*this,indices?indices->size():all.size()};}
};
struct WalkGrid {
    static constexpr int columns=42,rows=48,meters=3;
    static int col(float x){return glm::clamp(int(floorf(x/meters))+columns/2,0,columns-1);}
    static int row(float z){return glm::clamp(int(floorf(z/meters))+rows/2,0,rows-1);}
    struct Cell {std::vector<unsigned> walls,barriers,decks,steps,faces;};
    std::vector<Cell> cells;
    // Foot contacts and uphill path probes need only their immediate
    // triangles. Keep one-metre bins separate from the wider body queries.
    static constexpr int width=columns*meters,height=rows*meters;
    static int surfaceX(float x){return glm::clamp(int(floorf(x))+width/2,0,width-1);}
    static int surfaceZ(float z){return glm::clamp(int(floorf(z))+height/2,0,height-1);}
    struct Surface {std::vector<unsigned> tiles,terrain,springs;};
    std::vector<Surface> surfaces;
    const Surface& surface(vec2 p) const {return surfaces[surfaceZ(p.y)*width+surfaceX(p.x)];}
    size_t nWalls=0,nBarriers=0,nDecks=0,nSteps=0,nFaces=0,nTiles=0,nTerrain=0,nSprings=0;
    const Cell& at(vec2 p) const {return cells[row(p.y)*columns+col(p.x)];}
};

struct World {
    std::map<std::pair<int,int>,Block> blocks;
    std::array<Mesh,ShapeCount> shapes;
    std::vector<Obstacle> walls;
    std::vector<Light> lights;
    std::vector<Obstacle> hulls;
    std::vector<Deck> decks,shelters;
    std::vector<Barrier> barriers,faces;
    std::vector<RoofFacet> tiles;
    std::vector<RoofFacet> terrain,springs;
    std::vector<StairRun> steps;
    std::vector<Door> doors;
    WalkGrid grid;
    void indexPaths();
    Neighbors<Obstacle> nearWalls(vec2 p) const {
        return {walls,!grid.cells.empty()&&grid.nWalls==walls.size()?&grid.at(p).walls:nullptr};
    }
    Neighbors<Barrier> nearBarriers(vec2 p) const {
        return {barriers,!grid.cells.empty()&&grid.nBarriers==barriers.size()?&grid.at(p).barriers:nullptr};
    }
    Neighbors<Barrier> nearFaces(vec2 p) const {
        return {faces,!grid.cells.empty()&&grid.nFaces==faces.size()?&grid.at(p).faces:nullptr};
    }
    Neighbors<RoofFacet> nearTiles(vec2 p) const {
        return {tiles,!grid.surfaces.empty()&&grid.nTiles==tiles.size()?&grid.surface(p).tiles:nullptr};
    }
    // Point query only. Slopes are dy/dx and dy/dz in world space.
    Neighbors<RoofFacet> nearTerrain(vec2 p) const {
        return {terrain,!grid.surfaces.empty()&&grid.nTerrain==terrain.size()?&grid.surface(p).terrain:nullptr};
    }
    float terrainAt(vec2 p,vec2* incline=nullptr) const;
    float springAt(vec2 p) const;
    Neighbors<StairRun> nearSteps(vec2 p) const {
        return {steps,!grid.cells.empty()&&grid.nSteps==steps.size()?&grid.at(p).steps:nullptr};
    }
    Neighbors<Deck> nearDecks(vec2 p) const {
        return {decks,!grid.cells.empty()&&grid.nDecks==decks.size()?&grid.at(p).decks:nullptr};
    }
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
    // Register the exposed portion of a roof in world coordinates.
    void roofQuad(vec3 a,vec3 b,vec3 c,vec3 d);
    void roofBeam(vec3 a,vec3 b,float r,vec3 colour,Surface material=Trim);
    void panel(vec3 a,vec3 b,vec3 c,vec3 d,vec3 col,Surface mat,vec2 uv={1,1},vec2 offset={0,0},
               bool support=true);
    void wall(vec3 p,float x,float z,float angle=0,float height=2.48f);
    void faceBarrier(vec3 center,vec3 size);
    void light(vec3 p,float size);
    void lantern(vec3 hook,float s=1,bool yellow=false,int print=FortuneMark);
    void sign(vec3 p,vec2 size,int id,vec3 col,float angle=0);
    void roof(vec3 base,float halfWidth,float halfDepth,float height,float hip,float curl);
    void house(vec3 front,float width,float depth,float angle,int style,bool rear=false);
    void pavilion(vec3 origin);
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
    void deck(vec3 surfaceCenter,float width,float depth,const char* label,bool passBelow=false);
    void barrier(vec3 center,vec3 size);
    void shelter(vec3 ceiling,float width,float depth);
    void stairs(vec3 lower,vec3 upper,float width,int count,const char* label,Surface finish=Wood);
    void door(vec3 sill,float width,float height,vec3 wood,const char* label);
    void riverLanding(bool theatre);
    int nearbyDoor(vec3 feet) const;
    bool toggleDoor(vec3 feet);
    void tickDoors(float dt,vec3 feet);
    std::optional<StairBlock> stairBlock(vec2 p,float foot,float height,float radius=0,float curb=.05f) const;
    const StairRun* stepAt(vec2 p,float referenceY) const;
    bool onSteps(vec2 p,float y) const {return stepAt(p,y)!=nullptr;}
    // Only planted boots use supports such as narrow rails or beams.
    // Picking a destination must find the physical tread on the route.
    float footing(vec2 p,float referenceY,bool perched=false) const;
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
// The skeleton, walking eye and contacts share one scale. Street and stair
// geometry remain measured in metres, including the height of a riser.
constexpr float travelerScale=.88f;
constexpr float eyeHeight=1.82f*travelerScale;
constexpr float walkHeight=1.97f*travelerScale;
constexpr float soleMargin=.007f; // Allow a resting sole to straddle a narrow rim.
constexpr float shoulderRadius=.248f*travelerScale, shinRadius=.205f*travelerScale;
constexpr float defaultFov=74.f, minFov=55.f, maxFov=82.f;
constexpr float followDefault=3.10f,followMin=1.8f,followMax=5.2f;
constexpr float pitchLimit=82.f;
constexpr float portraitDefault=1.79f,portraitMin=.99f,portraitMax=4.29f;
// The canoe belongs to the player even while tied up. Keep the steering
// heading independent from the mouse, just as we do when walking.
struct Canoe {
    enum State { Moored, Boarding, Paddling, Landing, Calling };
    State state=Moored;
    vec2 center{1.767f,32.f},origin{},target{1.767f,32.f};
    float yaw=0,beginYaw=0,endYaw=0,turnRate=0,speed=0;
    float beginBody=0,drive=0,cycle=0,weight=0,transition=0;
    float pushOff=1.f,bankSide=0.f;
    // Command blend in the paddler's frame. The load follows the
    // working blade, while released eddies stay behind in the water.
    struct Blade {
        float pull=1,sweep=0,brace=0,braceSide=1,backwash=0,load=0;
        float contact=0,frequency=0;
        // Signed seconds pressing into a solid stop. Positive at the bow.
        float heldAtStop=0;
        vec2 trail{};
        std::array<vec4,2> eddies{};
    } blade;
    // One roll for the hull, the hips on the bench and both footrests.
    static float hullRoll(float lean){return .136f*lean;}
    // Along-keel and cross-keel velocities are both physical speeds.
    // Retain the entry tangent while a painter draws the hull to shore.
    float drift=0,mooringTime=0,entrySpin=0;
    vec2 entryVelocity{};
    vec3 pier{};
    int destination=6;
    enum Approach { Direct, Sideways, Diagonal } approach=Direct;
    bool active() const {return state!=Moored&&state!=Calling;}
    bool seated() const {return weight>.001f;}
    int blockedEnd() const {
        if(state!=Paddling||std::abs(blade.heldAtStop)<.36f)return 0;
        return blade.heldAtStop>0?1:-1;
    }
    void leave(){
        if(!active())return;
        state=Moored;center=target;yaw=0;
        weight=drive=speed=drift=turnRate=bankSide=0;
        cycle=0;blade={};mooringTime=entrySpin=0;entryVelocity={};approach=Direct;
        pushOff=1.f;
    }
    vec2 forward() const {return {sinf(glm::radians(yaw)),-cosf(glm::radians(yaw))};}
};
// World-space locomotion shared by navigation, the follow rig, the outfit
// and the HUD. The camera eye remains the authoritative player anchor.
struct Traverse {
    enum Phase { Walk, Climb, Mantle, Air, Glide, Swim };
    Phase phase=Walk;
    float stamina=1,age=0,cycle=0,progress=0,wing=0,bank=0,impact=0;
    float ledge=0,reach=0,altitude=0,glideMeters=0;
    // Heights measured from the soles. Keep the camera anchor independent
    // of breathing, stroke motion and the displacement of individual waves.
    float immersion=0,swimBlend=0,waterLevel=0,waterDepth=0,stroke=0;
    // Springs flow directly over sloping rock. Keep the walking
    // controller and all of its ledge checks while wading there.
    bool spring=false;
    bool swimming() const {return phase==Swim;}
    bool wading() const {return phase==Walk&&immersion>.001f;}
    bool inWater() const {return swimming()||wading();}
    vec3 velocity{},normal{},grip{};
    bool nearby=false,exhausted=false,perched=false;
    bool active() const {return phase!=Walk;}
    bool controlling() const {return active()||(wading()&&!spring);}
    bool landedGlide() const {return !active()&&!wading()&&glideMeters>=2.f;}
    bool flying() const {return phase==Air||phase==Glide;}
    bool climbing() const {return phase==Climb||phase==Mantle;}
    vec3 start{},end{};
    // A splash is anchored to the impact point even if the swimmer turns.
    vec3 splash{};
    float spray=0,burst=0;
    bool autoUp=false,autoView=false,manualView=false;
    int surface=-1;
    float cooldown=0,rest=0,delay=0,turnRate=0,reroute=0;
    float pitchTrim=0; // Signed pitch input after the glider has taken up the load.
    float timer=0,launch=0;
    vec2 takeoff{};
};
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
    Canoe boat;
    Traverse traverse;
    unsigned relocation=0; // Explicit cuts can return to a spot only a single step away.
    vec3 forward() const;
    vec3 feet()const{return eye-up(eyeHeight);}
    bool following()const{return (thirdPerson||inspecting||traverse.autoView)&&!fly&&!tour;}
    void inspect();
    void perspective(const World& w,bool third);
    void jump(int i);
    void toggleTour(const World& world);
    void toggleFlight(const World& world);
    void move(const World& world,vec3 input,float distance,bool allowDrop=false);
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
    float bellStrike=-50.f;
    bool temporal=true;
    bool firstBody=true;
    bool shadow=true, reflection=true, particles=true, outline=false, ao=true;
};
}

