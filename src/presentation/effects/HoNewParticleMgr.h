#ifndef _HO_NEW_PARTICLE_MGR_
#define _HO_NEW_PARTICLE_MGR_

#include <memory>
#include <vector>
#include <string>
#include <unordered_map>


using namespace std;

struct HoNewParticleMatRes
{
    int     matNum;
    string  matName;
};

// Startup preloads 325 scripts with the Assassin, Shaman and Martial Artist
// skills. Reserve the full bound up front so cached script pointers remain
// stable during preloading.
#define MAX_TOKEN_VECTORS   1024

class HoNewParticleScriptRes
{
public:
    string name;
    //string script;
    HoNewParticleEmitterTokenizer emitterTokenizer;
    bool Endless = false;
};

//스크립트 해석기
class HoNewParticleResMgr
{
    public:
        HoNewParticleResMgr()
        {
            init();
        }

        ~HoNewParticleResMgr()
        {

        }

    private:

        int NumScriptRes;
        // Each script's index by its name in upper case: FindScript compares names without case.
        std::unordered_map<std::string, int> ScriptIndex;
        std::vector<HoNewParticleScriptRes> ScriptRes; //스크립트 정보들..

        std::vector<HoNewParticleMatRes > MatRes; //리소스 정보..

    public:
        void init();
        // A new effect material group: the parsed scripts stay, their textures are registered again on use.
        void ResetMaterials();
		//void clear();
		bool LoadScript(char *scr);
        HoNewParticleScriptRes *AddScript(char *scr, char *indexName = "test");
        HoNewParticleScriptRes *FindScript(const char *find);

        int AddTexture(const char *mat);
		int SearchingAddTexture(const char *directory);
};

// Particle ids carry the slot's generation: an id kept after its emitter was reused names nothing.
class HoNewParticleMgr
{
    public:
        // The ePT client's bound (0x12c).
        static constexpr int Capacity = 300;

        void    Init();  // stops every emitter; ids handed out before stay invalid
        bool    Running = false;

        void    Main(float elapsedTime, float timeDelta);
        void    Draw(int x, int y, int z, int ax, int ay, int az);
        bool    IsRunning() { return Running; }

        [[nodiscard]] int Start(HoNewParticleScriptRes *scriptRes, POINT3D pos, float startDelay = 0.f);
        [[nodiscard]] int Start(const char *fileName, POINT3D pos, float startDelay = 0.f);
        // For a particle nobody stops: an endless script is cut after a few seconds instead of emitting forever.
        void    StartOneShot(HoNewParticleScriptRes *scriptRes, POINT3D pos, float startDelay = 0.f);
        void    StartOneShot(const char *fileName, POINT3D pos, float startDelay = 0.f);

        void    SetPos(int partID, Priston::Render::Float3 pos);
        void    SetAttachPos(int partID, Priston::Render::Float3 pos);
        void    SetStop(int partID);
        void    SetFastStop(int partID);
        void    SetAngle(int partID, POINT3D angle);

        bool    GetRunning(int partID);
        void    SetRendering(int partID, BOOL flag);
        int     RunningCount() const;

    private:
        struct Slot
        {
            std::unique_ptr<HoNewParticleEmitter> Emitter;
            int Generation = 0;
        };
        std::vector<Slot> Slots;

        HoNewParticleEmitter *RunningEmitter(int partID);
};



extern HoNewParticleResMgr  g_NewParticleResMgr; //파티클 리소스 메니저..
extern HoNewParticleMgr     g_NewParticleMgr; //파티클 에미터 메니저...

#endif
