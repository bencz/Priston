
#define		MAX_PATTERN		256
#define		MAX_STAGEOBJ		1024


struct smSTAGE_OBJ3D
{

	smPAT3D *BipPattern;
	smPAT3D *Pattern;
	POINT3D Posi;
	POINT3D Angle;

	smSTAGE_OBJ3D *LinkObj;
	int sum;
	int LastDrawTime;

};

// smSTAGE_OBJECT remains part of the shared engine because the server loads the
// same stage data.  The client installs these callbacks when its render device is
// ready, keeping backend resources out of the shared stage representation.
using smStageObjectDrawCallback = int (*)(smSTAGE_OBJ3D* object,
	const POINT3D* camera, const POINT3D* cameraAngle, DWORD renderTime);
using smStageObjectReleaseCallback = void (*)(smSTAGE_OBJ3D* object);

void smSetStageObjectRenderCallbacks(smStageObjectDrawCallback drawCallback,
	smStageObjectReleaseCallback releaseCallback);
void smAdvanceStageObjectFrame(smSTAGE_OBJ3D *object, DWORD now);


class smSTAGE_OBJECT
{
public:
	smSTAGE_OBJ3D *ObjectMap[MAP_SIZE][MAP_SIZE];

	smSTAGE_OBJ3D mObj[MAX_STAGEOBJ];
	int nObj;
	POINT3D Camera;
	POINT3D CameraAngle;

	int SumCnt;

	smSTAGE_OBJECT();
	~smSTAGE_OBJECT();

	int AddObject(smPAT3D *Pat, int x, int y, int z, int angX, int angY, int angZ);

	int AddObject(smPAT3D *Pat);

	int AddObjectFile(char *szFile, char *szBipFile = 0);

	int Draw(smSTAGE_OBJ3D *object);
	int Draw(int x, int y, int z, int ax, int ay, int az);

};
