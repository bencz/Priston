#include "LegacyBinaryReader.h"
#include <memory>
#include <cstdint>
#include <limits>

#include "smd3d.h"
#include "smLib3d/LegacyLoadContext.h"
#include "smFileFormat.h"
#include "core/diagnostics/Log.h"

#include <map>
#include <tuple>
#include <vector>

#ifndef PRISTON_CPU_X86_FAMILY
#if defined(_M_IX86) || defined(_M_X64) || defined(__i386__) || defined(__x86_64__)
#define PRISTON_CPU_X86_FAMILY 1
#else
#define PRISTON_CPU_X86_FAMILY 0
#endif
#endif

#if PRISTON_CPU_X86_FAMILY
#include <smmintrin.h>
#endif
#include <stddef.h>

#include "core/CpuFeatures.h"

#define		CLIP_OUT		-32767
#define		ANGCLIP			ANGLE_MASK

#if defined(_MSC_VER)
#define SM_FORCEINLINE __forceinline
#define SM_NOINLINE __declspec(noinline)
#define SM_TARGET_SSE41
#else
#define SM_FORCEINLINE inline
#define SM_NOINLINE
#define SM_TARGET_SSE41 __attribute__((target("sse4.1")))
#endif


int	DEBUG_OBJSUM = 0;








smPOINT3D	smTestVertex;

DWORD		smObjFixPos = 0;

namespace
{
	smPatternReleaseCallback patternReleaseCallback = nullptr;
	const DWORD kFileTexLinkBase = 0x10000000;

	int FileTexLinkIndex(DWORD filePointer, DWORD fileBase)
	{
		if(!filePointer || !fileBase || filePointer < fileBase)
			return -1;
		DWORD offset = filePointer - fileBase;
		if((offset % sizeof(smTEXLINK_FILE32)) != 0)
			return -1;
		return (int)(offset / sizeof(smTEXLINK_FILE32));
	}

	DWORD FileTexLinkPointer(const smTEXLINK *base, const smTEXLINK *value)
	{
		if(!base || !value)
			return 0;
		ptrdiff_t index = value - base;
		if(index < 0)
			return 0;
		return kFileTexLinkBase + (DWORD)index * sizeof(smTEXLINK_FILE32);
	}

#if PRISTON_CPU_X86_FAMILY
		SM_TARGET_SSE41 SM_FORCEINLINE int Dot3Sse41(__m128i xyz, int c0, int c1, int c2)
	{
		__m128i coeff = _mm_set_epi32(0, c2, c1, c0);
		__m128i product = _mm_mullo_epi32(xyz, coeff);
		product = _mm_add_epi32(product, _mm_srli_si128(product, 8));
		product = _mm_add_epi32(product, _mm_srli_si128(product, 4));
		return _mm_cvtsi128_si32(product);
	}

		SM_TARGET_SSE41 SM_FORCEINLINE void TransformVertexPositionSse41(smVERTEX *out, const smVERTEX *vertex, const smMATRIX *matrix)
	{
		__m128i xyz = _mm_set_epi32(0, vertex->z, vertex->y, vertex->x);
		int rx = Dot3Sse41(xyz, matrix->_11, matrix->_21, matrix->_31);
		int ry = Dot3Sse41(xyz, matrix->_12, matrix->_22, matrix->_32);
		int rz = Dot3Sse41(xyz, matrix->_13, matrix->_23, matrix->_33);
		out->x = (rx >> FLOATNS) + matrix->_41;
		out->z = (ry >> FLOATNS) + matrix->_42;
		out->y = (rz >> FLOATNS) + matrix->_43;
	}

		SM_TARGET_SSE41 SM_FORCEINLINE void TransformVertexNormalSse41(smVERTEX *out, const smVERTEX *vertex, const smMATRIX *matrix)
	{
		__m128i xyz = _mm_set_epi32(0, vertex->nz, vertex->ny, vertex->nx);
		int rx = Dot3Sse41(xyz, matrix->_11, matrix->_21, matrix->_31);
		int ry = Dot3Sse41(xyz, matrix->_12, matrix->_22, matrix->_32);
		int rz = Dot3Sse41(xyz, matrix->_13, matrix->_23, matrix->_33);
		out->nx = (rx >> FLOATNS) + matrix->_41;
		out->nz = (ry >> FLOATNS) + matrix->_42;
		out->ny = (rz >> FLOATNS) + matrix->_43;
	}

		SM_TARGET_SSE41 SM_NOINLINE void WorldFormSse41(smVERTEX *worldVertex, const smVERTEX *vertices, int vertexCount, const smMATRIX *world, const smMATRIX *normal)
	{
		for(int i = 0; i < vertexCount; ++i)
		{
			TransformVertexPositionSse41(&worldVertex[i], &vertices[i], world);
			TransformVertexNormalSse41(&worldVertex[i], &vertices[i], normal);
		}
	}

		SM_TARGET_SSE41 SM_NOINLINE void WorldFormPhysiqueSse41(smVERTEX *worldVertex, const smVERTEX *vertices, smOBJ3D **physique, int vertexCount, bool newNormal)
	{
		for(int i = 0; i < vertexCount; ++i)
		{
			const smOBJ3D *bone = physique[i];
			TransformVertexPositionSse41(&worldVertex[i], &vertices[i], &bone->mWorld);
			TransformVertexNormalSse41(&worldVertex[i], &vertices[i], newNormal ? &bone->mWorld : &bone->mLocal);
		}
	}
	#endif
}

void smSetPatternReleaseCallback(smPatternReleaseCallback callback)
{
	patternReleaseCallback = callback;
}







int TestScreenView(int x, int y, int z, int Bound, POINT3D *LocalAngle, POINT3D *GlobalAngle)
{
	std::int64_t bounds;
	int pz;
	int gx, gy, gz;
	int Trig[6];

	smPOINT3D	smTestVertex;
	smVERTEX	ZeroVertex;

	ZeroVertex.x = 0;
	ZeroVertex.y = 0;
	ZeroVertex.z = 0;

	gx = (-GlobalAngle->x) & ANGCLIP;
	gy = (-GlobalAngle->y) & ANGCLIP;
	gz = (-GlobalAngle->z) & ANGCLIP;

	smTestVertex.SetTo(&ZeroVertex);
	smTestVertex.Move(x, y, z);

	Trig[0] = GetSin[gx] >> FLOATDS;
	Trig[1] = GetCos[gx] >> FLOATDS;
	Trig[2] = GetSin[gy] >> FLOATDS;
	Trig[3] = GetCos[gy] >> FLOATDS;
	Trig[4] = GetSin[gz] >> FLOATDS;
	Trig[5] = GetCos[gz] >> FLOATDS;

	smTestVertex.GlobalRotate(Trig);

	pz = smTestVertex.Z >> FLOATNS;

	if((std::int64_t(pz) + Bound) > 0 && (pz < ViewPointLen))
	{
		if(pz == 0) pz = 1;
		pz = abs(pz);
		bounds = (std::int64_t(Bound) * viewdistZ) / pz;

		if((smTestVertex.x2d + bounds) > 0 &&
			(smTestVertex.x2d - bounds) < smViewportWidth &&
		   (smTestVertex.y2d + bounds) > 0 &&
		   (smTestVertex.y2d - bounds) < smViewportHeight)

			return TRUE;
	}

	return FALSE;
}





smPOINT3D::smPOINT3D()
{

}

smPOINT3D::smPOINT3D(smVERTEX *pv)
{
	SetTo(pv);
}

smPOINT3D::~smPOINT3D()
{

}

void smPOINT3D::SetTo(smVERTEX *pv)
{
	pVertex = pv;

	rx = pv->x;
	ry = pv->y;
	rz = pv->z;

	sx = pv->nx;
	sy = pv->ny;
	sz = pv->nz;
}


void smPOINT3D::xform2d()
{

	if(Z > 0)
	{
		// Positions stay Q8/int32. The intermediate pixel projection must be
		// wider: even ordinary map coordinates times a 4K focal distance overflow.
		const std::int64_t px = std::int64_t(MidX) + (std::int64_t(X) * viewdistZ) / Z;
		const std::int64_t py = std::int64_t(MidY) - (std::int64_t(Y) * viewdistZ) / Z;
		if(px < std::numeric_limits<int>::min() || px > std::numeric_limits<int>::max() ||
		   py < std::numeric_limits<int>::min() || py > std::numeric_limits<int>::max())
		{
			x2d = y2d = CLIP_OUT;
			return;
		}
		x2d = static_cast<int>(px);
		y2d = static_cast<int>(py);
	}
	else
	{
		x2d = CLIP_OUT;
		y2d = CLIP_OUT;
	}
}


void smPOINT3D::GlobalRotate(int *trig)
{
	int i, j, k;


	i = (wz * trig[2] + wx * trig[3]) >> FLOATNS;
	j = wy;
	k = (wz * trig[3] - wx * trig[2]) >> FLOATNS;


	Y = (j * trig[1] - k * trig[0]) >> FLOATNS;
	Z = (j * trig[0] + k * trig[1]) >> FLOATNS;
	j = Y;


	X = (i * trig[5] - j * trig[4]) >> FLOATNS;
	Y = (i * trig[4] + j * trig[5]) >> FLOATNS;

	xform2d();
}


void smPOINT3D::Move(int dx, int dy, int dz)
{
	ox = dx << FLOATNS;
	oy = dy << FLOATNS;
	oz = dz << FLOATNS;

	GlobalXform();
}


void smPOINT3D::GlobalXform()
{
	wx = rx + ox;
	wy = ry + oy;
	wz = rz + oz;
}







smOBJ3D::smOBJ3D()
{
	NodeName[0] = 0;
	NodeParent[0] = 0;
	smIdentityMatrix(Tm);

	pParent = 0;

	TmRot = 0;
	TmPos = 0;
	TmScale = 0;
	TmRotCnt = 0;
	TmPosCnt = 0;
	TmScaleCnt = 0;
	TmPrevRot = 0;

	Face = 0;
	Vertex = 0;
	TexLink = 0;

	Physique = 0;

}

smOBJ3D::~smOBJ3D()
{

	if(TmScale) delete[] TmScale;
	if(TmPos) delete[] TmPos;
	if(TmRot) delete[] TmRot;
	if(TmPrevRot) delete[] TmPrevRot;

	if(TexLink) delete[] TexLink;
	if(Physique) delete[] Physique;
	if(Face) delete[] Face;
	if(Vertex) delete[] Vertex;

}

smOBJ3D::smOBJ3D(int nv, int nf)
{
	NodeName[0] = 0;
	NodeParent[0] = 0;
	smIdentityMatrix(Tm);

	pParent = 0;

	TmRot = 0;
	TmPos = 0;
	TmScale = 0;
	TmPrevRot = 0;
	TmRotCnt = 0;
	TmPosCnt = 0;
	TmScaleCnt = 0;

	Face = 0;
	Vertex = 0;
	TexLink = 0;

	Physique = 0;

	Init(nv, nf, 0);

}




void smOBJ3D::Init(int nv, int nf, int pFlag)
{
	int cnt;

	MaxVertex = nv;
	MaxFace = nf;

	nVertex = 0;
	nFace = 0;

	dBound = 0;
	Bound = 0;

	maxX = maxY = maxZ = 0;
	minX = minY = minZ = 0;

	ColorEffect = TRUE;

	ClipStates = (SMCLIP_NEARZ | SMCLIP_FARZ | SMCLIP_LEFT | SMCLIP_RIGHT | SMCLIP_TOP | SMCLIP_BOTTOM);

	Vertex = new smVERTEX[nv];
	Face = new smFACE[nf];

	TexLink = new smTEXLINK[nf * 2];
	nTexLink = 0;


	if(pFlag)
	{
		Physique = new smOBJ3D *[nv];
		for(cnt = 0; cnt < nv; cnt++) Physique[cnt] = 0;
	}

	Posi.x = 0;
	Posi.y = 0;
	Posi.z = 0;

	Angle.x = 0;
	Angle.y = 0;
	Angle.z = 0;

	ZeroVertex.x = 0;
	ZeroVertex.y = 0;
	ZeroVertex.z = 0;

	TmFrameCnt = 0;

	smIdentityMatrix(mLocal);



}


int smOBJ3D::AddVertex(int x, int y, int z)
{
	int bound;
	int mx, my, mz;

	// Refuse to write past the allocated capacity. For valid models nVertex never
	// reaches MaxVertex here (the file's declared count matches the data), so this
	// is a no-op; for a malformed/inconsistent file it drops the extra vertices
	// instead of overflowing the heap.
	if(nVertex >= MaxVertex)
		return -1;

	Vertex[nVertex].x = x;
	Vertex[nVertex].y = y;
	Vertex[nVertex].z = z;
	nVertex++;



	mx = abs(x);
	my = abs(y);
	mz = abs(z);

	if(maxX < mx) maxX = mx;
	if(maxZ < my) maxZ = my;
	if(maxY < mz) maxY = mz;


	mx = x >> FLOATNS;
	my = y >> FLOATNS;
	mz = z >> FLOATNS;

	bound = abs((mx*mx) + (my*my) + (mz*mz));

	if(dBound < bound) dBound = bound;

	if(nVertex == MaxVertex)
		Bound = (int)sqrt((long double)dBound);

	return nVertex - 1;
}


int smOBJ3D::AddFace(int a, int b, int c)
{
	// Capacity guard (see AddVertex): no-op for valid models, prevents heap overflow
	// on a file whose face count is smaller than the faces actually listed.
	if(nFace >= MaxFace)
		return -1;

	Face[nFace].v[0] = a;
	Face[nFace].v[1] = b;
	Face[nFace].v[2] = c;
	Face[nFace].v[3] = 0;

	Face[nFace].lpTexLink = 0;

	nFace++;

	return nFace - 1;
}


int smOBJ3D::SetFaceMaterial(int FaceNum, int MatNum)
{
	Face[FaceNum].v[3] = MatNum;

	return TRUE;
}


int smOBJ3D::AddTexLink(int FaceNum, smTEXTUREHANDLE **hTex, smFTPOINT *t1, smFTPOINT *t2, smFTPOINT *t3)
{
	int cnt;
	smTEXLINK	*tl;


	TexLink[nTexLink].u[0] = t1->u;
	TexLink[nTexLink].v[0] = t1->v;
	TexLink[nTexLink].u[1] = t2->u;
	TexLink[nTexLink].v[1] = t2->v;
	TexLink[nTexLink].u[2] = t3->u;
	TexLink[nTexLink].v[2] = t3->v;
	TexLink[nTexLink].hTexture = hTex;
	TexLink[nTexLink].NextTex = 0;


	if(!Face[FaceNum].lpTexLink)
	{

		Face[FaceNum].lpTexLink = &TexLink[nTexLink];
	}
	else
	{

		tl = Face[FaceNum].lpTexLink;

		for(cnt = 0; cnt < 8; cnt++)
		{
			if(!tl->NextTex)
			{

				tl->NextTex = &TexLink[nTexLink];
				break;
			}
			else
			{

				tl = tl->NextTex;
			}

		}
	}

	nTexLink++;

	return nTexLink - 1;
}


int smOBJ3D::AddTexLinkTP(int FaceNum, smTEXTUREHANDLE **hTex, smTPOINT *t1, smTPOINT *t2, smTPOINT *t3)
{
	smFTPOINT f1, f2, f3;

	f1.u = ((float)t1->u) / 256;
	f1.v = ((float)t1->v) / 256;
	f2.u = ((float)t2->u) / 256;
	f2.v = ((float)t2->v) / 256;
	f3.u = ((float)t3->u) / 256;
	f3.v = ((float)t3->v) / 256;

	return AddTexLink(FaceNum, hTex, &f1, &f2, &f3);
}


int smOBJ3D::AddFace(int a, int b, int c, smTPOINT *t1, smTPOINT *t2, smTPOINT *t3)
{
	int num;
	smFTPOINT f1, f2, f3;

	f1.u = ((float)t1->u) / 256;
	f1.v = ((float)t1->v) / 256;
	f2.u = ((float)t2->u) / 256;
	f2.v = ((float)t2->v) / 256;
	f3.u = ((float)t3->u) / 256;
	f3.v = ((float)t3->v) / 256;

	num = AddFace(a, b, c);
	AddTexLink(num, 0, &f1, &f2, &f3);

	return num;
}


void smOBJ3D::ZeroNormals()
{
	int cnt;

	for(cnt = 0; cnt < nVertex; cnt++)
	{
		Vertex[cnt].nx = 0;
		Vertex[cnt].ny = 0;
		Vertex[cnt].nz = 0;
	}



	Head &= (~OBJ_HEAD_TYPE_NEW_NORMAL);

}


void smOBJ3D::SetGNormals()
{
	// SetGNormals stores position + direction. Set the representation flag here,
	// including in-memory meshes that have not passed through SaveFile yet.
	Head |= OBJ_HEAD_TYPE_NEW_NORMAL;
	int cnt;
	float i, j, k, d;
	smVERTEX *p1, *p2, *p3;
	int *VNormalCnt;

	VNormalCnt = new int[nVertex];

	for(cnt = 0; cnt < nVertex; cnt++)
	{
		Vertex[cnt].nx = 0;
		Vertex[cnt].ny = 0;
		Vertex[cnt].nz = 0;
		VNormalCnt[cnt] = 0;
	}


	for(cnt = 0; cnt < nFace; cnt++)
	{

		p1 = &Vertex[Face[cnt].v[0]];
		p2 = &Vertex[Face[cnt].v[1]];
		p3 = &Vertex[Face[cnt].v[2]];


		i = (float)(((p2->y - p1->y) * (p3->z - p1->z)) - ((p2->z - p1->z) * (p3->y - p1->y)));
		j = (float)(((p2->z - p1->z) * (p3->x - p1->x)) - ((p2->x - p1->x) * (p3->z - p1->z)));
		k = (float)(((p2->x - p1->x) * (p3->y - p1->y)) - ((p2->y - p1->y) * (p3->x - p1->x)));

		d = (float)sqrt((double)((i * i) + (j * j) + (k * k)));
		i = (float)(i / d * 32767);
		j = (float)(j / d * 32767);
		k = (float)(k / d * 32767);


		p1->nx += (int)i; p1->ny += (int)j; p1->nz += (int)k;
		VNormalCnt[Face[cnt].v[0]]++;

		p2->nx += (int)i; p2->ny += (int)j; p2->nz += (int)k;
		VNormalCnt[Face[cnt].v[1]]++;

		p3->nx += (int)i; p3->ny += (int)j; p3->nz += (int)k;
		VNormalCnt[Face[cnt].v[2]]++;
	}


	for(cnt = 0; cnt < nVertex; cnt++)
	{
		if(VNormalCnt[cnt])
		{
			Vertex[cnt].nx /= VNormalCnt[cnt];
			Vertex[cnt].ny /= VNormalCnt[cnt];
			Vertex[cnt].nz /= VNormalCnt[cnt];



			Vertex[cnt].nx += Vertex[cnt].x;
			Vertex[cnt].ny += Vertex[cnt].y;
			Vertex[cnt].nz += Vertex[cnt].z;



		}
	}

	delete[] VNormalCnt;

}


void smOBJ3D::SortMatrial()
{
	int cnt1, cnt2;

	smFACE tempFace;


	for(cnt1 = 0; cnt1 < nFace; cnt1++)
	{
		for(cnt2 = cnt1; cnt2 < nFace; cnt2++)
		{
			if(Face[cnt1].v[3] > Face[cnt2].v[3])
			{
				memcpy(&tempFace, &Face[cnt1], sizeof(smFACE));
				memcpy(&Face[cnt1], &Face[cnt2], sizeof(smFACE));
				memcpy(&Face[cnt2], &tempFace, sizeof(smFACE));
			}
		}
	}
}


void smOBJ3D::SortVertex()
{
	// Merge vertices that share an exact (x,y,z) position and drop any vertex no
	// face references, then compact and reindex the faces. This is behaviourally
	// equivalent to the original O(nVertex^2 * nFace) in-place compaction (keep the
	// lowest-indexed vertex of each duplicate group, preserve original order) but
	// runs in O(nVertex log nVertex + nFace) using a position map.
	if(nVertex <= 0)
		return;

	// 1) canonical[i] = lowest index sharing vertex i's exact position.
	std::vector<int> canonical((size_t)nVertex);
	{
		std::map<std::tuple<int, int, int>, int> firstSeen;
		for(int i = 0; i < nVertex; i++)
		{
			std::tuple<int, int, int> key(Vertex[i].x, Vertex[i].y, Vertex[i].z);
			std::map<std::tuple<int, int, int>, int>::iterator it = firstSeen.find(key);
			if(it == firstSeen.end())
			{
				firstSeen.insert(std::make_pair(key, i));
				canonical[i] = i;
			}
			else
			{
				canonical[i] = it->second;
			}
		}
	}

	// 2) Mark canonical vertices actually used by a face.
	std::vector<char> used((size_t)nVertex, 0);
	for(int f = 0; f < nFace; f++)
	{
		for(int c = 0; c < 3; c++)
		{
			int v = Face[f].v[c];
			if(v >= 0 && v < nVertex)
				used[canonical[v]] = 1;
		}
	}

	// 3) Assign compacted indices to surviving (canonical && used) vertices,
	//    preserving their original order.
	std::vector<int> oldToNew((size_t)nVertex, -1);
	int newCount = 0;
	for(int i = 0; i < nVertex; i++)
	{
		if(canonical[i] == i && used[i])
			oldToNew[i] = newCount++;
	}

	// 4) Move surviving vertices (and physique entries) down in place. Each target
	//    index is <= its source, so a forward pass never clobbers unread data.
	for(int i = 0; i < nVertex; i++)
	{
		int n = oldToNew[i];
		if(n >= 0 && n != i)
		{
			Vertex[n] = Vertex[i];
			if(Physique)
				Physique[n] = Physique[i];
		}
	}

	// 5) Reindex faces through canonical -> compacted index.
	for(int f = 0; f < nFace; f++)
	{
		for(int c = 0; c < 3; c++)
		{
			int v = Face[f].v[c];
			if(v >= 0 && v < nVertex)
				Face[f].v[c] = oldToNew[canonical[v]];
		}
	}

	nVertex = newCount;
}


void smOBJ3D::ReformTM()
{
	int cnt;
	int x, y, z;
	smMATRIX q;
	int scale;


	if(!pParent)
	{
		scale = (sx + sy + sz) / 3;
		if(scale != 0)
		{
			Tm._11 = (Tm._11 << FLOATNS) / scale;
			Tm._12 = (Tm._12 << FLOATNS) / scale;
			Tm._13 = (Tm._13 << FLOATNS) / scale;
			Tm._21 = (Tm._21 << FLOATNS) / scale;
			Tm._22 = (Tm._22 << FLOATNS) / scale;
			Tm._23 = (Tm._23 << FLOATNS) / scale;
			Tm._31 = (Tm._31 << FLOATNS) / scale;
			Tm._32 = (Tm._32 << FLOATNS) / scale;
			Tm._33 = (Tm._33 << FLOATNS) / scale;







		}
	}
	else
	{
		scale = (pParent->sx + pParent->sy + pParent->sz) / 3;

		if(scale != 0)
		{
			Tm._11 = (Tm._11 << FLOATNS) / scale;
			Tm._12 = (Tm._12 << FLOATNS) / scale;
			Tm._13 = (Tm._13 << FLOATNS) / scale;
			Tm._21 = (Tm._21 << FLOATNS) / scale;
			Tm._22 = (Tm._22 << FLOATNS) / scale;
			Tm._23 = (Tm._23 << FLOATNS) / scale;
			Tm._31 = (Tm._31 << FLOATNS) / scale;
			Tm._32 = (Tm._32 << FLOATNS) / scale;
			Tm._33 = (Tm._33 << FLOATNS) / scale;
		}
	}

	smMatrixInvert(q, Tm);
	memcpy(&TmInvert, &q, sizeof(smMATRIX));


	for(cnt = 0; cnt < nVertex; cnt++)
	{

		x = Vertex[cnt].x * q._11 +
			Vertex[cnt].y * q._21 +
			Vertex[cnt].z * q._31;

		y = Vertex[cnt].x * q._12 +
			Vertex[cnt].y * q._22 +
			Vertex[cnt].z * q._32;

		z = Vertex[cnt].x * q._13 +
			Vertex[cnt].y * q._23 +
			Vertex[cnt].z * q._33;

		Vertex[cnt].x = (x >> FLOATNS) + q._41;
		Vertex[cnt].y = (y >> FLOATNS) + q._42;
		Vertex[cnt].z = (z >> FLOATNS) + q._43;



		x = Vertex[cnt].nx * q._11 +
			Vertex[cnt].ny * q._21 +
			Vertex[cnt].nz * q._31;

		y = Vertex[cnt].nx * q._12 +
			Vertex[cnt].ny * q._22 +
			Vertex[cnt].nz * q._32;

		z = Vertex[cnt].nx * q._13 +
			Vertex[cnt].ny * q._23 +
			Vertex[cnt].nz * q._33;

		Vertex[cnt].nx = (x >> FLOATNS) + q._41;
		Vertex[cnt].ny = (y >> FLOATNS) + q._42;
		Vertex[cnt].nz = (z >> FLOATNS) + q._43;

	}
}


void smOBJ3D::ReformPhysique()
{
	int cnt;
	int x, y, z;
	smMATRIX q;
	smOBJ3D *pBone;

	for(cnt = 0; cnt < nVertex; cnt++)
	{

		pBone = Physique[cnt];

		smMatrixInvert(q, pBone->Tm);

		x = Vertex[cnt].x * q._11 +
			Vertex[cnt].y * q._21 +
			Vertex[cnt].z * q._31;

		y = Vertex[cnt].x * q._12 +
			Vertex[cnt].y * q._22 +
			Vertex[cnt].z * q._32;

		z = Vertex[cnt].x * q._13 +
			Vertex[cnt].y * q._23 +
			Vertex[cnt].z * q._33;


		Vertex[cnt].x = (x >> FLOATNS) + q._41;
		Vertex[cnt].y = (y >> FLOATNS) + q._42;
		Vertex[cnt].z = (z >> FLOATNS) + q._43;



		x = Vertex[cnt].nx * q._11 +
			Vertex[cnt].ny * q._21 +
			Vertex[cnt].nz * q._31;

		y = Vertex[cnt].nx * q._12 +
			Vertex[cnt].ny * q._22 +
			Vertex[cnt].nz * q._32;

		z = Vertex[cnt].nx * q._13 +
			Vertex[cnt].ny * q._23 +
			Vertex[cnt].nz * q._33;


		Vertex[cnt].nx = (x >> FLOATNS) + q._41;
		Vertex[cnt].ny = (y >> FLOATNS) + q._42;
		Vertex[cnt].nz = (z >> FLOATNS) + q._43;

	}
}





int smOBJ3D::TestRotate(int x, int y, int z, POINT3D *LocalAngle, POINT3D *GlobalAngle)
{
	std::int64_t bounds;
	int pz;

	int gx, gy, gz;

	gx = (-GlobalAngle->x) & ANGCLIP;
	gy = (-GlobalAngle->y) & ANGCLIP;
	gz = (-GlobalAngle->z) & ANGCLIP;


	smTestVertex.SetTo(&ZeroVertex);
	smTestVertex.Move(x, y, z);

	Trig[0] = GetSin[gx] >> FLOATDS;
	Trig[1] = GetCos[gx] >> FLOATDS;
	Trig[2] = GetSin[gy] >> FLOATDS;
	Trig[3] = GetCos[gy] >> FLOATDS;
	Trig[4] = GetSin[gz] >> FLOATDS;
	Trig[5] = GetCos[gz] >> FLOATDS;

	smTestVertex.GlobalRotate(Trig);

	pz = smTestVertex.Z >> FLOATNS;


	if((std::int64_t(pz) + Bound) > 0 && (pz < ViewPointLen))
	{
		if(pz == 0) pz = 1;
		pz = abs(pz);
		bounds = (std::int64_t(Bound) * viewdistZ) / pz;

		if((smTestVertex.x2d + bounds) > 0 &&
			(smTestVertex.x2d - bounds) < smViewportWidth &&
		   (smTestVertex.y2d + bounds) > 0 &&
		   (smTestVertex.y2d - bounds) < smViewportHeight)

			return TRUE;
	}

	return FALSE;
}


int smOBJ3D::GetRotFrame(smFMATRIX &gmat, smFMATRIX *PrevRot, smTM_ROT *tmRot, int frame, SMotionStEndInfo *lpFrameInfo)

{

	float qx, qy, qz, qw;
	float ax, ay, az, aw;
	float bx, by, bz, bw;
	int cnt;
	int s, e, ch, sh;
	float alpha;

	cnt = 0;

	if(tmRot[cnt].frame > frame) return frame;

	while(1)
	{
		s = tmRot[cnt].frame;
		e = tmRot[cnt + 1].frame;
		if(s <= frame && e > frame) break;
		cnt++;
	}

	ch = e - s;
	sh = frame - s;

	alpha = (float)sh / (float)ch;

	ax = tmRot[cnt].x;
	ay = tmRot[cnt].y;
	az = tmRot[cnt].z;
	aw = tmRot[cnt].w;

	bx = tmRot[cnt + 1].x;
	by = tmRot[cnt + 1].y;
	bz = tmRot[cnt + 1].z;
	bw = tmRot[cnt + 1].w;



	if(lpFrameInfo && e > (int)lpFrameInfo->EndFrame)
	{
		::CopyMemory(&gmat, &PrevRot[cnt], sizeof(smFMATRIX));
		return s;
	}




	D3DMath_QuaternionSlerp(qx, qy, qz, qw, 0, 0, 0, 0, bx, by, bz, bw, alpha);



	smFMatrixFromQuaternion(gmat, qx, qy, qz, qw);
	smFMatrixMult(gmat, PrevRot[cnt], gmat);


	return s;
}



int smOBJ3D::GetPosFrame(float &x, float &y, float &z, smTM_POS *tmPos, int frame)
{
	int s, e, ch, sh;
	int	cnt = 0;



	float alpha;


	if(tmPos[cnt].frame > frame) return frame;

	while(1)
	{
		s = tmPos[cnt].frame;
		e = tmPos[cnt + 1].frame;
		if(s <= frame && e > frame) break;
		cnt++;
	}

	ch = e - s;
	sh = frame - s;



	alpha = float(sh) / float(ch);

	x = tmPos[cnt].x + ((tmPos[cnt + 1].x - tmPos[cnt].x) * alpha);
	y = tmPos[cnt].y + ((tmPos[cnt + 1].y - tmPos[cnt].y) * alpha);
	z = tmPos[cnt].z + ((tmPos[cnt + 1].z - tmPos[cnt].z) * alpha);


	return s;
}


int smOBJ3D::GetScaleFrame(int &x, int &y, int &z, smTM_SCALE *tmSclae, int frame)
{
	int s, e, ch, sh;
	int	cnt = 0;
	int alpha;

	if(tmSclae[cnt].frame > frame) return frame;

	while(1)
	{
		s = tmSclae[cnt].frame;
		e = tmSclae[cnt + 1].frame;
		if(s <= frame && e > frame) break;
		cnt++;
	}

	ch = e - s;
	sh = frame - s;
	alpha = (sh << 8) / ch;

	x = tmSclae[cnt].x + (((tmSclae[cnt + 1].x - tmSclae[cnt].x) * alpha) >> 8);
	y = tmSclae[cnt].y + (((tmSclae[cnt + 1].y - tmSclae[cnt].y) * alpha) >> 8);
	z = tmSclae[cnt].z + (((tmSclae[cnt + 1].z - tmSclae[cnt].z) * alpha) >> 8);
	return s;
}


int smOBJ3D::GetTmFramePos(int frame)
{
	int cnt;

	if(TmFrameCnt > 0)
	{
		for(cnt = 0; cnt < TmFrameCnt; cnt++)
		{
			if(TmPosFrame[cnt].PosCnt > 0 && TmPosFrame[cnt].StartFrame <= frame &&
			   TmPosFrame[cnt].EndFrame > frame)
			{

				return TmPosFrame[cnt].PosNum;

			}
		}

	}

	return -1;
}


int smOBJ3D::GetTmFrameScale(int frame)
{
	int cnt;

	if(TmFrameCnt > 0)
	{
		for(cnt = 0; cnt < TmFrameCnt; cnt++)
		{
			if(TmScaleFrame[cnt].PosCnt > 0 && TmScaleFrame[cnt].StartFrame <= frame &&
			   TmScaleFrame[cnt].EndFrame > frame)
			{

				return TmScaleFrame[cnt].PosNum;

			}
		}

	}

	return -1;
}


int smOBJ3D::GetTmFrameRot(int frame)
{
	int cnt;

	if(TmFrameCnt > 0)
	{
		for(cnt = 0; cnt < TmFrameCnt; cnt++)
		{
			if(TmRotFrame[cnt].PosCnt > 0 && TmRotFrame[cnt].StartFrame <= frame &&
			   TmRotFrame[cnt].EndFrame > frame)
			{

				return TmRotFrame[cnt].PosNum;

			}
		}

	}

	return -1;
}


int smOBJ3D::TmTalkAnimation(int frame)
{


	smFMATRIX qmat;


	int cnt;
	int NumTmRot, NumTmPos, NumTmScale;

	smFMATRIX	fMat;
	smMATRIX	Mat;




	smFIdentityMatrix(qmat);




	NumTmRot = GetTmFrameRot(frame);
	NumTmPos = GetTmFramePos(frame);
	NumTmScale = GetTmFrameScale(frame);


	if(TmFrameCnt && (NumTmRot >= 0 || NumTmPos >= 0 || NumTmScale > 0))
	{
		if(TmRotCnt > 0 && NumTmRot >= 0)
		{
			cnt = GetRotFrame(qmat, &TmPrevRot[NumTmRot], &TmRot[NumTmRot], frame);
		}
		else
		{


			smFMatrixFromMatrix(qmat, TmRotate);

		}


		if(TmScaleCnt > 0 && NumTmScale >= 0)
		{
			smIdentityMatrix(Mat);
			GetScaleFrame(Mat._11, Mat._22, Mat._33, &TmScale[NumTmScale], frame);


			smFMatrixFromMatrix(fMat, Mat);
			smFMatrixMult(qmat, qmat, fMat);

		}

		if(TmPosCnt > 0 && NumTmPos >= 0)
		{
			GetPosFrame(qmat._41, qmat._42, qmat._43, &TmPos[NumTmPos], frame);
		}
		else
		{













			{


				qmat._41 = float(px) / fONE;
				qmat._42 = float(py) / fONE;
				qmat._43 = float(pz) / fONE;

			}
		}

		memcpy(&TmResult, &qmat, sizeof(qmat));
	}
	else
		smFIdentityMatrix(TmResult);

	return TRUE;
}


int smOBJ3D::TmAnimation(int frame, int ax, int ay, int az, smPAT3D *TalkPattern, SMotionStEndInfo *lpFrameInfo)
{


	smFMATRIX qmat;


	smMATRIX	rX, rY, rZ;
	int cnt;
	int NumTmRot, NumTmPos, NumTmScale;

	smFMATRIX	fMat;
	smMATRIX	Mat;




	smFIdentityMatrix(qmat);




	NumTmRot = GetTmFrameRot(frame);
	NumTmPos = GetTmFramePos(frame);
	NumTmScale = GetTmFrameScale(frame);



	smFMATRIX *lpTalkResult = NULL;
	for(int cnt2 = 0; cnt2 < TalkPattern->nObj3d; cnt2++)
	{
		if(stricmp(TalkPattern->obj3d[cnt2]->NodeName, NodeName) == 0)
		{
			lpTalkResult = &TalkPattern->obj3d[cnt2]->TmResult;
			break;
		}
	}


	if(lpTalkResult == NULL)
	{
		if((!TmFrameCnt && (TmRotCnt > 0 || TmPosCnt > 0 || TmScaleCnt > 0)) ||
			(TmFrameCnt && (NumTmRot >= 0 || NumTmPos >= 0 || NumTmScale > 0)))
		{
			if(TmFrameCnt)
			{
				if(TmRotCnt > 0 && NumTmRot >= 0)
				{
					cnt = GetRotFrame(qmat, &TmPrevRot[NumTmRot], &TmRot[NumTmRot], frame, lpFrameInfo);
				}
				else
				{


					smFMatrixFromMatrix(qmat, TmRotate);

				}


				if(TmScaleCnt > 0 && NumTmScale >= 0)
				{
					smIdentityMatrix(Mat);
					GetScaleFrame(Mat._11, Mat._22, Mat._33, &TmScale[NumTmScale], frame);


					smFMatrixFromMatrix(fMat, Mat);
					smFMatrixMult(qmat, qmat, fMat);

				}

				if(TmPosCnt > 0 && NumTmPos >= 0)
				{
					GetPosFrame(qmat._41, qmat._42, qmat._43, &TmPos[NumTmPos], frame);
				}
				else
				{













					{


						qmat._41 = float(px) / fONE;
						qmat._42 = float(py) / fONE;
						qmat._43 = float(pz) / fONE;

					}
				}
			}
			else
			{

				if(TmRotCnt > 0 && TmRot[TmRotCnt - 1].frame > frame)
				{
					cnt = GetRotFrame(qmat, TmPrevRot, TmRot, frame, lpFrameInfo);
				}
				else
				{


					smFMatrixFromMatrix(qmat, TmRotate);

				}


				if(TmScaleCnt > 0 && TmScale[TmScaleCnt - 1].frame > frame)
				{
					smIdentityMatrix(Mat);
					GetScaleFrame(Mat._11, Mat._22, Mat._33, TmScale, frame);


					smFMatrixFromMatrix(fMat, Mat);
					smFMatrixMult(qmat, qmat, fMat);

				}


				if(TmPosCnt > 0 && TmPos[TmPosCnt - 1].frame > frame)
				{
					GetPosFrame(qmat._41, qmat._42, qmat._43, TmPos, frame);
				}
				else
				{













					{


						qmat._41 = float(px) / fONE;
						qmat._42 = float(py) / fONE;
						qmat._43 = float(pz) / fONE;

					}
				}
			}
		}
		else
		{
			if(pParent)
			{


				smMatrixMult(Mat, Tm, pParent->TmInvert);
				smFMatrixFromMatrix(qmat, Mat);

			}
			else
			{


				smFMatrixFromMatrix(qmat, Tm);

			}
		}
	}
	else
		memcpy(&qmat, lpTalkResult, sizeof(qmat));


	if(pParent)
	{


		smFMatrixMult(TmResult, qmat, pParent->TmResult);

	}
	else
	{


		memcpy(&TmResult, &qmat, sizeof(qmat));

	}

	if(ax == 0 && ay == 0 && az == 0)
	{
		smIdentityMatrix(mLocal);
		smMatrixFromFMatrix(mWorld, TmResult);
	}
	else
	{
		smIdentityMatrix(rX);
		smIdentityMatrix(rY);
		smIdentityMatrix(rZ);

		smRotateXMatrix(rX, ax);
		smRotateZMatrix(rY, ay);
		smRotateYMatrix(rZ, az);



		smMatrixMult(mLocal, rZ, rX);
		smMatrixMult(mLocal, mLocal, rY);


		smMatrixFromFMatrix(Mat, TmResult);
		smMatrixMult(mWorld, Mat, mLocal);
	}

	return TRUE;
}


int smOBJ3D::TmAnimation(int frame, int ax, int ay, int az, SMotionStEndInfo *lpFrameInfo, const smMATRIX *sharedLocal)
{


	smFMATRIX qmat;


	smMATRIX	rX, rY, rZ;
	int cnt;
	int NumTmRot, NumTmPos, NumTmScale;

	smFMATRIX	fMat;
	smMATRIX	Mat;




	smFIdentityMatrix(qmat);




	NumTmRot = GetTmFrameRot(frame);
	NumTmPos = GetTmFramePos(frame);
	NumTmScale = GetTmFrameScale(frame);


	if((!TmFrameCnt && (TmRotCnt > 0 || TmPosCnt > 0 || TmScaleCnt > 0)) ||
		(TmFrameCnt && (NumTmRot >= 0 || NumTmPos >= 0 || NumTmScale > 0)))
	{
		if(TmFrameCnt)
		{
			if(TmRotCnt > 0 && NumTmRot >= 0)
			{
				cnt = GetRotFrame(qmat, &TmPrevRot[NumTmRot], &TmRot[NumTmRot], frame, lpFrameInfo);
			}
			else
			{


				smFMatrixFromMatrix(qmat, TmRotate);

			}


			if(TmScaleCnt > 0 && NumTmScale >= 0)
			{
				smIdentityMatrix(Mat);
				GetScaleFrame(Mat._11, Mat._22, Mat._33, &TmScale[NumTmScale], frame);


				smFMatrixFromMatrix(fMat, Mat);
				smFMatrixMult(qmat, qmat, fMat);

			}

			if(TmPosCnt > 0 && NumTmPos >= 0)
			{
				GetPosFrame(qmat._41, qmat._42, qmat._43, &TmPos[NumTmPos], frame);
			}
			else
			{













				{


					qmat._41 = float(px) / fONE;
					qmat._42 = float(py) / fONE;
					qmat._43 = float(pz) / fONE;

				}
			}
		}
		else
		{

			if(TmRotCnt > 0 && TmRot[TmRotCnt - 1].frame > frame)
			{
				cnt = GetRotFrame(qmat, TmPrevRot, TmRot, frame, lpFrameInfo);
			}
			else
			{


				smFMatrixFromMatrix(qmat, TmRotate);

			}


			if(TmScaleCnt > 0 && TmScale[TmScaleCnt - 1].frame > frame)
			{
				smIdentityMatrix(Mat);
				GetScaleFrame(Mat._11, Mat._22, Mat._33, TmScale, frame);


				smFMatrixFromMatrix(fMat, Mat);
				smFMatrixMult(qmat, qmat, fMat);

			}


			if(TmPosCnt > 0 && TmPos[TmPosCnt - 1].frame > frame)
			{
				GetPosFrame(qmat._41, qmat._42, qmat._43, TmPos, frame);
			}
			else
			{













				{


					qmat._41 = float(px) / fONE;
					qmat._42 = float(py) / fONE;
					qmat._43 = float(pz) / fONE;

				}
			}
		}
	}
	else
	{
		if(pParent)
		{


			smMatrixMult(Mat, Tm, pParent->TmInvert);
			smFMatrixFromMatrix(qmat, Mat);

		}
		else
		{


			smFMatrixFromMatrix(qmat, Tm);

		}
	}


	if(pParent)
	{


		smFMatrixMult(TmResult, qmat, pParent->TmResult);

	}
	else
	{


		memcpy(&TmResult, &qmat, sizeof(qmat));

	}

	if(ax == 0 && ay == 0 && az == 0)
	{
		smIdentityMatrix(mLocal);
		smMatrixFromFMatrix(mWorld, TmResult);
	}
	else if(sharedLocal)
	{
		// The global-angle matrix is identical for every bone in a pass, so the
		// pattern-level loop builds it once and passes it in. Reusing it is bit-for-
		// bit the same as recomputing rZ*rX*rY below.
		memcpy(&mLocal, sharedLocal, sizeof(smMATRIX));

		smMatrixFromFMatrix(Mat, TmResult);
		smMatrixMult(mWorld, Mat, mLocal);
	}
	else
	{
		smIdentityMatrix(rX);
		smIdentityMatrix(rY);
		smIdentityMatrix(rZ);

		smRotateXMatrix(rX, ax);
		smRotateZMatrix(rY, ay);
		smRotateYMatrix(rZ, az);



		smMatrixMult(mLocal, rZ, rX);
		smMatrixMult(mLocal, mLocal, rY);


		smMatrixFromFMatrix(Mat, TmResult);
		smMatrixMult(mWorld, Mat, mLocal);
	}

	return TRUE;
}


int smOBJ3D::WorldForm(smVERTEX *worldVertex, int maxVertex)
{
	smVERTEX	*pV;
	smMATRIX	*mMat;

	int cnt;
	int rx, ry, rz;

	if(!worldVertex || maxVertex < nVertex)
		return FALSE;

#if PRISTON_CPU_X86_FAMILY
	static const bool useSse41 = Priston::GetCpuFeatures().sse41;
	if(useSse41)
	{
		if(Physique)
			WorldFormPhysiqueSse41(worldVertex, Vertex, Physique, nVertex, (Head & OBJ_HEAD_TYPE_NEW_NORMAL) != 0);
		else
			WorldFormSse41(worldVertex, Vertex, nVertex, &mWorld, (Head & OBJ_HEAD_TYPE_NEW_NORMAL) ? &mWorld : &mLocal);
		return TRUE;
	}
#endif

	if(Physique)
	{
		for(cnt = 0; cnt < nVertex; cnt++)
		{


			pV = &Vertex[cnt];
			mMat = &Physique[cnt]->mWorld;

			rx = pV->x * mMat->_11 +
				pV->y * mMat->_21 +
				pV->z * mMat->_31;

			ry = pV->x * mMat->_12 +
				pV->y * mMat->_22 +
				pV->z * mMat->_32;

			rz = pV->x * mMat->_13 +
				pV->y * mMat->_23 +
				pV->z * mMat->_33;

			worldVertex[cnt].x = (rx >> FLOATNS) + mMat->_41;
			worldVertex[cnt].z = (ry >> FLOATNS) + mMat->_42;
			worldVertex[cnt].y = (rz >> FLOATNS) + mMat->_43;



			if(Head & OBJ_HEAD_TYPE_NEW_NORMAL)
				mMat = &Physique[cnt]->mWorld;
			else
				mMat = &Physique[cnt]->mLocal;


			rx = pV->nx * mMat->_11 +
				pV->ny * mMat->_21 +
				pV->nz * mMat->_31;

			ry = pV->nx * mMat->_12 +
				pV->ny * mMat->_22 +
				pV->nz * mMat->_32;

			rz = pV->nx * mMat->_13 +
				pV->ny * mMat->_23 +
				pV->nz * mMat->_33;

			worldVertex[cnt].nx = (rx >> FLOATNS) + mMat->_41;
			worldVertex[cnt].nz = (ry >> FLOATNS) + mMat->_42;
			worldVertex[cnt].ny = (rz >> FLOATNS) + mMat->_43;


		}
	}
	else
	{
		for(cnt = 0; cnt < nVertex; cnt++)
		{


			pV = &Vertex[cnt];

			rx = pV->x * mWorld._11 +
				pV->y * mWorld._21 +
				pV->z * mWorld._31;

			ry = pV->x * mWorld._12 +
				pV->y * mWorld._22 +
				pV->z * mWorld._32;

			rz = pV->x * mWorld._13 +
				pV->y * mWorld._23 +
				pV->z * mWorld._33;

			worldVertex[cnt].x = (rx >> FLOATNS) + mWorld._41;
			worldVertex[cnt].z = (ry >> FLOATNS) + mWorld._42;
			worldVertex[cnt].y = (rz >> FLOATNS) + mWorld._43;



			if(Head & OBJ_HEAD_TYPE_NEW_NORMAL)
				mMat = &mWorld;
			else
				mMat = &mLocal;

			rx = pV->nx * mMat->_11 +
				pV->ny * mMat->_21 +
				pV->nz * mMat->_31;

			ry = pV->nx * mMat->_12 +
				pV->ny * mMat->_22 +
				pV->nz * mMat->_32;

			rz = pV->nx * mMat->_13 +
				pV->ny * mMat->_23 +
				pV->nz * mMat->_33;

			worldVertex[cnt].nx = (rx >> FLOATNS) + mMat->_41;
			worldVertex[cnt].nz = (ry >> FLOATNS) + mMat->_42;
			worldVertex[cnt].ny = (rz >> FLOATNS) + mMat->_43;

		}
	}

	return TRUE;
}


void smOBJ3D::SetPosi(POINT3D *point, POINT3D *angle)
{

	Posi.x = point->x;
	Posi.y = point->y;
	Posi.z = point->z;

	Angle.x = angle->x;
	Angle.y = angle->y;
	Angle.z = angle->z;

}


int smOBJ3D::GetSaveSize()
{
	int size;

	size = sizeof(smOBJ3D_FILE32);
	size += sizeof(smVERTEX) * nVertex;
	size += sizeof(smFACE_FILE32) * nFace;
	size += sizeof(smTEXLINK_FILE32) * nTexLink;

	size += sizeof(smTM_ROT) * TmRotCnt;
	size += sizeof(smTM_POS) * TmPosCnt;
	size += sizeof(smTM_SCALE) * TmScaleCnt;
	size += sizeof(smMATRIX) * TmRotCnt;

	if(Physique)
		size += 32 * nVertex;

	return size;
}


int smOBJ3D::SaveFile(HANDLE hFile)
{
	DWORD	dwAcess;
	char	szBuff[64];
	int		cnt;
	int		size;

	Head = 0x41424344;



	Head |= OBJ_HEAD_TYPE_NEW_NORMAL;


	smOBJ3D_FILE32 fileObject = {};
	fileObject.Head = Head;
	fileObject.TexLink = nTexLink > 0 ? kFileTexLinkBase : 0;
	fileObject.Physique = Physique ? 1 : 0;
	fileObject.ZeroVertex = ZeroVertex;
	fileObject.maxZ = maxZ;
	fileObject.minZ = minZ;
	fileObject.maxY = maxY;
	fileObject.minY = minY;
	fileObject.maxX = maxX;
	fileObject.minX = minX;
	fileObject.dBound = dBound;
	fileObject.Bound = Bound;
	fileObject.MaxVertex = MaxVertex;
	fileObject.MaxFace = MaxFace;
	fileObject.nVertex = nVertex;
	fileObject.nFace = nFace;
	fileObject.nTexLink = nTexLink;
	fileObject.ColorEffect = ColorEffect;
	fileObject.ClipStates = ClipStates;
	fileObject.Posi = Posi;
	fileObject.CameraPosi = CameraPosi;
	fileObject.Angle = Angle;
	memcpy(fileObject.Trig, Trig, sizeof(fileObject.Trig));
	memcpy(fileObject.NodeName, NodeName, sizeof(fileObject.NodeName));
	memcpy(fileObject.NodeParent, NodeParent, sizeof(fileObject.NodeParent));
	fileObject.Tm = Tm;
	fileObject.TmInvert = TmInvert;
	fileObject.TmResult = TmResult;
	fileObject.TmRotate = TmRotate;
	fileObject.mWorld = mWorld;
	fileObject.mLocal = mLocal;
	fileObject.lFrame = lFrame;
	fileObject.qx = qx;
	fileObject.qy = qy;
	fileObject.qz = qz;
	fileObject.qw = qw;
	fileObject.sx = sx;
	fileObject.sy = sy;
	fileObject.sz = sz;
	fileObject.px = px;
	fileObject.py = py;
	fileObject.pz = pz;
	fileObject.TmRotCnt = TmRotCnt;
	fileObject.TmPosCnt = TmPosCnt;
	fileObject.TmScaleCnt = TmScaleCnt;
	memcpy(fileObject.TmRotFrame, TmRotFrame, sizeof(fileObject.TmRotFrame));
	memcpy(fileObject.TmPosFrame, TmPosFrame, sizeof(fileObject.TmPosFrame));
	memcpy(fileObject.TmScaleFrame, TmScaleFrame, sizeof(fileObject.TmScaleFrame));
	fileObject.TmFrameCnt = TmFrameCnt;

	size = WriteFile(hFile, &fileObject, sizeof(fileObject), &dwAcess, NULL);
	size += WriteFile(hFile, Vertex, sizeof(smVERTEX)	* nVertex, &dwAcess, NULL);

	smFACE_FILE32 *fileFaces = new smFACE_FILE32[nFace];
	for(cnt = 0; cnt < nFace; cnt++)
	{
		ZeroMemory(&fileFaces[cnt], sizeof(fileFaces[cnt]));
		memcpy(fileFaces[cnt].v, Face[cnt].v, sizeof(fileFaces[cnt].v));
		memcpy(fileFaces[cnt].t, Face[cnt].t, sizeof(fileFaces[cnt].t));
		fileFaces[cnt].lpTexLink = FileTexLinkPointer(TexLink, Face[cnt].lpTexLink);
	}
	size += WriteFile(hFile, fileFaces, sizeof(smFACE_FILE32) * nFace, &dwAcess, NULL);
	delete[] fileFaces;

	smTEXLINK_FILE32 *fileTexLinks = new smTEXLINK_FILE32[nTexLink];
	for(cnt = 0; cnt < nTexLink; cnt++)
	{
		ZeroMemory(&fileTexLinks[cnt], sizeof(fileTexLinks[cnt]));
		memcpy(fileTexLinks[cnt].u, TexLink[cnt].u, sizeof(fileTexLinks[cnt].u));
		memcpy(fileTexLinks[cnt].v, TexLink[cnt].v, sizeof(fileTexLinks[cnt].v));
		fileTexLinks[cnt].NextTex = FileTexLinkPointer(TexLink, TexLink[cnt].NextTex);
	}
	size += WriteFile(hFile, fileTexLinks, sizeof(smTEXLINK_FILE32) * nTexLink, &dwAcess, NULL);
	delete[] fileTexLinks;

	size += WriteFile(hFile, TmRot, sizeof(smTM_ROT)	* TmRotCnt, &dwAcess, NULL);
	size += WriteFile(hFile, TmPos, sizeof(smTM_POS)	* TmPosCnt, &dwAcess, NULL);
	size += WriteFile(hFile, TmScale, sizeof(smTM_SCALE)	* TmScaleCnt, &dwAcess, NULL);
	size += WriteFile(hFile, TmPrevRot, sizeof(smFMATRIX)	* TmRotCnt, &dwAcess, NULL);

	if(Physique)
	{
		for(cnt = 0; cnt < nVertex; cnt++)
		{
			ZeroMemory(szBuff, 32);
			strcpy_s(szBuff, Physique[cnt]->NodeName);
			size += WriteFile(hFile, szBuff, 32, &dwAcess, NULL);
		}
	}

	return size;
}


namespace
{
	// Upper bound on element counts read from model files. Counts above this (or
	// negative) indicate a corrupt or hostile header and are rejected before they
	// can drive a huge or integer-overflowing allocation. 8M elements is far above
	// any legitimate Priston model yet keeps count*sizeof(struct) well inside the
	// 32-bit size_t range on the Win32 build.
	const int kSmMaxElementCount = 8 * 1000 * 1000;

	inline bool smValidCount(int n)
	{
		return n >= 0 && n <= kSmMaxElementCount;
	}
}

int smOBJ3D::LoadFile(HANDLE hFile, smPAT3D *PatPhysique)
{
	try
	{
		Priston::LegacyBinaryReader reader(hFile);
		const auto fileObject = reader.Record<smOBJ3D_FILE32>();
		Head = fileObject.Head;
		DWORD oldTexLinkBase = fileObject.TexLink;
		bool hasPhysique = fileObject.Physique != 0;
		ZeroVertex = fileObject.ZeroVertex;
		maxZ = fileObject.maxZ;
		minZ = fileObject.minZ;
		maxY = fileObject.maxY;
		minY = fileObject.minY;
		maxX = fileObject.maxX;
		minX = fileObject.minX;
		dBound = fileObject.dBound;
		Bound = fileObject.Bound;
		MaxVertex = fileObject.nVertex;
		MaxFace = fileObject.nFace;
		nVertex = fileObject.nVertex;
		nFace = fileObject.nFace;
		nTexLink = fileObject.nTexLink;
		ColorEffect = fileObject.ColorEffect;
		ClipStates = fileObject.ClipStates;
		Posi = fileObject.Posi;
		CameraPosi = fileObject.CameraPosi;
		Angle = fileObject.Angle;
		memcpy(Trig, fileObject.Trig, sizeof(Trig));
		memcpy(NodeName, fileObject.NodeName, sizeof(NodeName));
		memcpy(NodeParent, fileObject.NodeParent, sizeof(NodeParent));
		pParent = 0;
		Tm = fileObject.Tm;
		TmInvert = fileObject.TmInvert;
		TmResult = fileObject.TmResult;
		TmRotate = fileObject.TmRotate;
		mWorld = fileObject.mWorld;
		mLocal = fileObject.mLocal;
		lFrame = fileObject.lFrame;
		qx = fileObject.qx;
		qy = fileObject.qy;
		qz = fileObject.qz;
		qw = fileObject.qw;
		sx = fileObject.sx;
		sy = fileObject.sy;
		sz = fileObject.sz;
		px = fileObject.px;
		py = fileObject.py;
		pz = fileObject.pz;
		TmRotCnt = fileObject.TmRotCnt;
		TmPosCnt = fileObject.TmPosCnt;
		TmScaleCnt = fileObject.TmScaleCnt;
		memcpy(TmRotFrame, fileObject.TmRotFrame, sizeof(TmRotFrame));
		memcpy(TmPosFrame, fileObject.TmPosFrame, sizeof(TmPosFrame));
		memcpy(TmScaleFrame, fileObject.TmScaleFrame, sizeof(TmScaleFrame));
		TmFrameCnt = fileObject.TmFrameCnt;
		Physique = 0;
		TmRot = 0;
		TmPos = 0;
		TmScale = 0;
		TmPrevRot = 0;

		Priston::LegacyBinaryReader::Require(smValidCount(nVertex) && smValidCount(nFace) && smValidCount(nTexLink) && smValidCount(TmRotCnt) && smValidCount(TmPosCnt) && smValidCount(TmScaleCnt), "Invalid object element count");
		Priston::LegacyBinaryReader::Require(TmFrameCnt >= 0 && TmFrameCnt <= 32, "Invalid object frame-table count");
		Priston::LegacyBinaryReader::Require(memchr(NodeName, 0, sizeof(NodeName)) && memchr(NodeParent, 0, sizeof(NodeParent)), "Unterminated object name");

		for (int frame = 0; frame < TmFrameCnt; ++frame)
		{
			const smFRAME_POS *tables[] = {&TmRotFrame[frame], &TmPosFrame[frame], &TmScaleFrame[frame]};
			const int counts[] = {TmRotCnt, TmPosCnt, TmScaleCnt};
			for (int table = 0; table < 3; ++table)
			{
				const auto &range = *tables[table];
				Priston::LegacyBinaryReader::Require(range.PosCnt >= 0 && ((range.PosCnt == 0 && range.PosNum == -1) || (range.PosNum >= 0 && range.PosNum <= counts[table] && range.PosCnt <= counts[table] - range.PosNum)),
													 "Invalid animation frame range");
			}
		}

		reader.CheckBytes(static_cast<std::uint64_t>(nVertex) * sizeof(smVERTEX));
		Vertex = new smVERTEX[nVertex];
		reader.Read(Vertex, sizeof(smVERTEX) * nVertex);

		auto fileFaces = reader.Array<smFACE_FILE32>(nFace);

		auto fileTexLinks = reader.Array<smTEXLINK_FILE32>(nTexLink);
		TexLink = new smTEXLINK[nTexLink];

		for (int cnt = 0; cnt < nTexLink; cnt++)
		{
			memcpy(TexLink[cnt].u, fileTexLinks[cnt].u, sizeof(TexLink[cnt].u));
			memcpy(TexLink[cnt].v, fileTexLinks[cnt].v, sizeof(TexLink[cnt].v));
			TexLink[cnt].hTexture = 0;
			int nextIndex = FileTexLinkIndex(fileTexLinks[cnt].NextTex, oldTexLinkBase);
			TexLink[cnt].NextTex = (nextIndex >= 0 && nextIndex < nTexLink) ? TexLink + nextIndex : 0;
		}

		Face = new smFACE[nFace];
		for (int cnt = 0; cnt < nFace; cnt++)
		{
			memcpy(Face[cnt].v, fileFaces[cnt].v, sizeof(Face[cnt].v));
			for (int corner = 0; corner < 3; ++corner)
			{
				Priston::LegacyBinaryReader::Require(Face[cnt].v[corner] < nVertex, "Invalid object face index");
			}
			memcpy(Face[cnt].t, fileFaces[cnt].t, sizeof(Face[cnt].t));
			int texLinkIndex = FileTexLinkIndex(fileFaces[cnt].lpTexLink, oldTexLinkBase);
			Face[cnt].lpTexLink = (texLinkIndex >= 0 && texLinkIndex < nTexLink) ? TexLink + texLinkIndex : 0;
		}
		fileFaces.clear();
		fileTexLinks.clear();

		reader.CheckBytes(static_cast<std::uint64_t>(TmRotCnt) * sizeof(smTM_ROT));
		TmRot = new smTM_ROT[TmRotCnt];
		reader.Read(TmRot, sizeof(smTM_ROT) * TmRotCnt);

		reader.CheckBytes(static_cast<std::uint64_t>(TmPosCnt) * sizeof(smTM_POS));
		TmPos = new smTM_POS[TmPosCnt];
		reader.Read(TmPos, sizeof(smTM_POS) * TmPosCnt);

		reader.CheckBytes(static_cast<std::uint64_t>(TmScaleCnt) * sizeof(smTM_SCALE));
		TmScale = new smTM_SCALE[TmScaleCnt];
		reader.Read(TmScale, sizeof(smTM_SCALE) * TmScaleCnt);

		reader.CheckBytes(static_cast<std::uint64_t>(TmRotCnt) * sizeof(smFMATRIX));
		TmPrevRot = new smFMATRIX[TmRotCnt];
		reader.Read(TmPrevRot, sizeof(smFMATRIX) * TmRotCnt);

		if (hasPhysique)
		{
			auto names = reader.Array<char>(static_cast<std::size_t>(nVertex) * 32);
			if (PatPhysique)
			{
				Physique = new smOBJ3D *[nVertex]();
			}
			for (int vertex = 0; vertex < nVertex; ++vertex)
			{
				char *name = names.data() + static_cast<std::size_t>(vertex) * 32;
				Priston::LegacyBinaryReader::Require(memchr(name, 0, 32) != nullptr, "Unterminated physique name");
				if (PatPhysique)
				{
					Physique[vertex] = PatPhysique->GetObjectFromName(name);
				}
			}
		}
		return 1;
	}
	catch (const std::exception &error)
	{
		Log::getInstance()->output(LOG_ERROR, "Object read failed: %s", error.what());
		return -1;
	}
}


smPAT3D::smPAT3D()
{
	Init();

}

smPAT3D::~smPAT3D()
{
	if(patternReleaseCallback)
		patternReleaseCallback(this);
	Close();
}

void smPAT3D::Init()
{

	nObj3d = 0;
	TmParent = 0;

	MaxFrame = 0;
	Frame = 0;

	SizeWidth = 0;
	SizeHeight = 0;

	Bound = 0;
	dBound = 0;

	TmFrameCnt = 0;

	TmLastFrame = -1;
	TmLastAngle.x = -1;
	TmLastAngle.y = -1;
	TmLastAngle.z = -1;

	for (int index = 0; index < 128; ++index)
	{
		TmSort[index] = index;
		selectedObjects_[index] = true;
	}

	smMaterialGroup = 0;

}


bool smPAT3D::SelectModelGroup(const _MODELGROUP &group)
{
	if (group.ModelNameCnt <= 0 || group.ModelNameCnt > 4 || nObj3d < 0 || nObj3d > 128)
	{
		return false;
	}
	bool selected[128] = {};
	for (int nameIndex = 0; nameIndex < group.ModelNameCnt; ++nameIndex)
	{
		const size_t slotBytes = sizeof(group.szModelName[nameIndex]);
		char name[sizeof(group.szModelName) + 1] = {};
		memcpy(name, group.szModelName[nameIndex], slotBytes);
		if (!name[0])
		{
			return false;
		}
		bool found = false;
		// Try the fixed-width name first. Only the last active name may extend
		// into unused slots, as written by the original unbounded INI writer.
		// Never consume another active name or bytes outside this group.
		for (int attempt = 0; attempt < 2 && !found; ++attempt)
		{
			if (attempt == 1)
			{
				if (nameIndex != group.ModelNameCnt - 1 || memchr(name, 0, slotBytes))
					break;
				const size_t remaining = sizeof(group.szModelName) - nameIndex * slotBytes;
				memcpy(name, reinterpret_cast<const char*>(group.szModelName) + nameIndex * slotBytes, remaining);
				if (!memchr(name, 0, remaining))
					break;
			}
			for (int objectIndex = 0; objectIndex < nObj3d; ++objectIndex)
			{
				const smOBJ3D *object = obj3d[objectIndex];
				if (object && memchr(object->NodeName, 0, sizeof(object->NodeName)) && _stricmp(object->NodeName, name) == 0)
				{
					selected[objectIndex] = true;
					found = true;
				}
			}
		}
		if (!found)
		{
			return false;
		}
	}
	memcpy(selectedObjects_, selected, sizeof(selected));
	return true;
}

bool smPAT3D::IsObjectSelected(int index) const
{
	return index >= 0 && index < nObj3d && index < 128 && selectedObjects_[index];
}

void smPAT3D::Close()
{
	int cnt;

	for(cnt = nObj3d - 1; cnt >= 0; cnt--)
	{
		delete obj3d[cnt];
		obj3d[cnt] = 0;
	}
	nObj3d = 0;

	if(smMaterialGroup)
	{
		delete smMaterialGroup;
		smMaterialGroup = 0;
	}
}


int smPAT3D::AddObject(smOBJ3D *obj)
{
	int frame;

	if(nObj3d < 128)
	{
		obj3d[nObj3d] = obj;
		nObj3d++;

		frame = 0;

		if(obj->TmRotCnt > 0 && obj->TmRot)
			frame = obj->TmRot[obj->TmRotCnt - 1].frame;
		if(obj->TmPosCnt > 0 && obj->TmPos)
			frame = obj->TmPos[obj->TmPosCnt - 1].frame;
		if(MaxFrame < frame)
			MaxFrame = frame;


		if(SizeWidth < obj->maxX) SizeWidth = obj->maxX;
		if(SizeWidth < obj->maxZ) SizeWidth = obj->maxZ;
		if(SizeHeight < obj->maxY) SizeHeight = obj->maxY;


		if(Bound < obj->Bound)
		{
			Bound = obj->Bound;
			dBound = obj->dBound;
		}


		return TRUE;
	}

	return FALSE;
}


int smPAT3D::ReformTM()
{
	int cnt;

	for(cnt = 0; cnt < nObj3d; cnt++)
	{
		obj3d[cnt]->SetGNormals();
		obj3d[cnt]->ReformTM();
	}

	return TRUE;
}


int smPAT3D::ReformPhysique()
{
	int cnt;

	for(cnt = 0; cnt < nObj3d; cnt++)
	{
		obj3d[cnt]->SetGNormals();
		obj3d[cnt]->ReformPhysique();
	}
	MaxFrame = TmParent->MaxFrame;

	return TRUE;
}


int smPAT3D::LinkObject()
{

	int cnt, cnt2, ocnt;


	for(cnt = 0; cnt < nObj3d; cnt++)
	{
		if(obj3d[cnt]->NodeParent[0])
		{
			for(ocnt = 0; ocnt < nObj3d; ocnt++)
			{
				if(_stricmp(obj3d[cnt]->NodeParent, obj3d[ocnt]->NodeName) == 0)
				{
					obj3d[cnt]->pParent = obj3d[ocnt];
					break;
				}
			}
		}
		else
			cnt2 = 0;
	}

	int NodeCnt = 0;


	for(cnt = 0; cnt < 128; cnt++) TmSort[cnt] = 0;


	for(cnt = 0; cnt < nObj3d; cnt++)
	{
		if(obj3d[cnt]->pParent == 0)
			TmSort[NodeCnt++] = cnt;
	}


	for(cnt2 = 0; cnt2 < nObj3d; cnt2++)
	{
		for(cnt = 0; cnt < nObj3d; cnt++)
		{
			if(obj3d[cnt]->pParent != 0 && obj3d[TmSort[cnt2]] == obj3d[cnt]->pParent)
			{
				TmSort[NodeCnt++] = cnt;
			}
		}
	}

	return TRUE;
}


smOBJ3D *smPAT3D::GetObjectFromName(char *name)
{
	for(int cnt = 0; cnt < nObj3d; cnt++)
	{
		if(_stricmp(obj3d[cnt]->NodeName, name) == 0)
			return obj3d[cnt];
	}

	return NULL;
}


void smPAT3D::ZeroNormals()
{
	for(int cnt = 0; cnt < nObj3d; cnt++)
	{
		obj3d[cnt]->ZeroNormals();
	}

}


void smPAT3D::SetPosi(POINT3D *point, POINT3D *angle)
{
	int cnt;

	Posi.x = point->x;
	Posi.y = point->y;
	Posi.z = point->z;

	Angle.x = angle->x;
	Angle.y = angle->y;
	Angle.z = angle->z;


	for(cnt = 0; cnt < nObj3d; cnt++)
	{
		obj3d[cnt]->SetPosi(point, angle);
	}

}


void smPAT3D::SetFixPosi()
{
	int cnt;
	POINT3D	pos, ang;


	Posi.x = obj3d[0]->Tm._41;
	Posi.y = obj3d[0]->Tm._43;
	Posi.z = obj3d[0]->Tm._42;

	Angle.x = 0;
	Angle.y = 0;
	Angle.z = 0;

	ang.x = 0;
	ang.y = 0;
	ang.z = 0;

	for(cnt = 0; cnt < nObj3d; cnt++)
	{
		pos.x = obj3d[cnt]->Tm._41;
		pos.y = obj3d[cnt]->Tm._43;
		pos.z = obj3d[cnt]->Tm._42;
		obj3d[cnt]->SetPosi(&pos, &ang);
	}

}

int smPAT3D::SetFrame(int frame, smPAT3D *TalkPattern, SMotionStEndInfo *lpFrameInfo)
{
	if(frame < 0 || TalkPattern->Frame < 0)
		return FALSE;

	TalkPattern->TmTalkAnimation(TalkPattern->Frame);

	if(TmParent)
		TmParent->TmAnimation(frame, Angle.x, Angle.y, Angle.z, TalkPattern, lpFrameInfo);
	else
		TmAnimation(frame, Angle.x, Angle.y, Angle.z, TalkPattern, lpFrameInfo);
	return TRUE;
}

int smPAT3D::TmTalkAnimation(int frame)
{
	int cnt;

	if(TmLastFrame == frame)
		return TRUE;

	TmLastFrame = frame;
	for(cnt = 0; cnt < nObj3d; cnt++)
	{
		obj3d[TmSort[cnt]]->TmTalkAnimation(frame);
	}

	return TRUE;
}

int smPAT3D::TmAnimation(int frame, int ax, int ay, int az, smPAT3D *TalkPattern, SMotionStEndInfo *lpFrameInfo)
{
	int cnt;

	if(TmLastFrame == frame && TmLastAngle.x == ax && TmLastAngle.y == ay && TmLastAngle.z == az)
		return TRUE;

	TmLastFrame = frame;
	TmLastAngle.x = ax;
	TmLastAngle.y = ay;
	TmLastAngle.z = az;

	for(cnt = 0; cnt < nObj3d; cnt++)
		obj3d[TmSort[cnt]]->TmAnimation(frame, ax, ay, az, TalkPattern, lpFrameInfo);

	return TRUE;

}


int smPAT3D::SetFrame(int frame, SMotionStEndInfo *lpFrameInfo)
{
	int cnt;

	if(frame < 0) return FALSE;

	if(TmParent)
	{
		TmParent->TmAnimation(frame, Angle.x, Angle.y, Angle.z, lpFrameInfo);
		for(cnt = 0; cnt < nObj3d; cnt++)
		{
			if(obj3d[cnt]->pParent)
			{
				memcpy(&obj3d[cnt]->mWorld, &obj3d[cnt]->pParent->mWorld, sizeof(smMATRIX));
			}
		}
	}
	else
		TmAnimation(frame, Angle.x, Angle.y, Angle.z, lpFrameInfo);

	return TRUE;
}


int smPAT3D::TmAnimation(int frame, int ax, int ay, int az, SMotionStEndInfo *lpFrameInfo)
{
	int cnt;

	if(TmLastFrame == frame &&
	   TmLastAngle.x == ax && TmLastAngle.y == ay && TmLastAngle.z == az)
		return TRUE;

	TmLastFrame = frame;
	TmLastAngle.x = ax;
	TmLastAngle.y = ay;
	TmLastAngle.z = az;

	// The global-angle matrix (rZ*rX*rY) is identical for every bone, so build it
	// once here and hand it to each bone instead of having all nObj3d bones rebuild
	// the same three rotation matrices + two multiplies. Bit-identical to the
	// per-bone path in smOBJ3D::TmAnimation.
	smMATRIX sharedLocal;
	const smMATRIX *sharedLocalPtr = NULL;
	if(ax != 0 || ay != 0 || az != 0)
	{
		smMATRIX rX, rY, rZ;
		smIdentityMatrix(rX);
		smIdentityMatrix(rY);
		smIdentityMatrix(rZ);

		smRotateXMatrix(rX, ax);
		smRotateZMatrix(rY, ay);
		smRotateYMatrix(rZ, az);

		smMatrixMult(sharedLocal, rZ, rX);
		smMatrixMult(sharedLocal, sharedLocal, rY);
		sharedLocalPtr = &sharedLocal;
	}

	for(cnt = 0; cnt < nObj3d; cnt++)
	{
		obj3d[TmSort[cnt]]->TmAnimation(frame, ax, ay, az, lpFrameInfo, sharedLocalPtr);
	}

	return TRUE;

}


int smPAT3D::LinkParentObject(smPAT3D *patParent, smOBJ3D *objParent)
{

	int cnt;

	TmParent = patParent;


	for(cnt = 0; cnt < nObj3d; cnt++)
	{
		obj3d[cnt]->pParent = objParent;
	}


	return TRUE;

}


static const char *szSMDFileHeader = "SMD Model data Ver 0.62";



int	smPAT3D::SaveFile(char *szFile)
{

	HANDLE	hFile;
	DWORD	dwAcess;
	int		cnt;
	int		pFile;
	int		size;

	smDFILE_HEADER	FileHeader;
	smDFILE_OBJINFO *FileObjInfo;


	strcpy_s(FileHeader.szHeader, szSMDFileHeader);


	if(smMaterialGroup)
		FileHeader.MatCounter = smMaterialGroup->MaterialCount;
	else
		FileHeader.MatCounter = 0;

	FileHeader.ObjCounter = nObj3d;


	FileObjInfo = new smDFILE_OBJINFO[nObj3d];


	pFile = sizeof(smDFILE_HEADER) + sizeof(smDFILE_OBJINFO) * nObj3d;

	FileHeader.MatFilePoint = pFile;


	if(smMaterialGroup)
		pFile += smMaterialGroup->GetSaveSize();

	FileHeader.First_ObjInfoPoint = pFile;

	FileHeader.TmFrameCounter = TmFrameCnt;
	memcpy(FileHeader.TmFrame, TmFrame, sizeof(smFRAME_POS) * OBJ_FRAME_SEARCH_MAX);



	for(cnt = 0; cnt < nObj3d; cnt++)
	{
		strcpy_s(FileObjInfo[cnt].szNodeName, obj3d[cnt]->NodeName);
		size = obj3d[cnt]->GetSaveSize();
		FileObjInfo[cnt].ObjFilePoint = pFile;
		FileObjInfo[cnt].Length = size;

		pFile += size;
	}


	hFile = CreateFile(szFile, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if(hFile == INVALID_HANDLE_VALUE) return FALSE;


	WriteFile(hFile, &FileHeader, sizeof(smDFILE_HEADER), &dwAcess, NULL);
	WriteFile(hFile, FileObjInfo, sizeof(smDFILE_OBJINFO) * nObj3d, &dwAcess, NULL);



	if(smMaterialGroup) smMaterialGroup->SaveFile(hFile);


	for(cnt = 0; cnt < nObj3d; cnt++)
	{
		size = obj3d[cnt]->SaveFile(hFile);
		if(!size)
		{
			CloseHandle(hFile);
			delete[] FileObjInfo;
			return FALSE;
		}
	}


	CloseHandle(hFile);
	delete[] FileObjInfo;

	return TRUE;
}

int smPAT3D::LoadFile(char *szFile, char *szNodeName)
{
	std::lock_guard<std::recursive_mutex> loadLock(Priston::LegacyLoadMutex());
	Close();
	Init();
	try
	{
		Priston::LegacyFileHandle file(szFile);
		Priston::LegacyBinaryReader reader(file.handle);
		const auto header = reader.Record<smDFILE_HEADER>();
		Priston::LegacyBinaryReader::Require(memcmp(header.szHeader, szSMDFileHeader, strlen(szSMDFileHeader) + 1) == 0, "Invalid pattern signature");
		Priston::LegacyBinaryReader::Require(header.ObjCounter >= 0 && header.ObjCounter <= 128, "Pattern exceeds 128 object slots");
		Priston::LegacyBinaryReader::Require(header.TmFrameCounter >= 0 && header.TmFrameCounter <= OBJ_FRAME_SEARCH_MAX, "Invalid pattern frame count");
		Priston::LegacyBinaryReader::Require(header.MatCounter >= 0 && header.MatCounter <= MATRIAL_MAX, "Invalid pattern material count");
		const auto objects = reader.Array<smDFILE_OBJINFO>(header.ObjCounter);
		TmFrameCnt = header.TmFrameCounter;
		memcpy(TmFrame, header.TmFrame, sizeof(TmFrame));
		if (header.MatCounter)
		{
			smMaterialGroup = new smMATERIAL_GROUP;
			Priston::LegacyBinaryReader::Require(smMaterialGroup->LoadFile(file.handle) != 0, "Invalid pattern materials");
		}
		const std::uint64_t firstObject = reader.Position();
		smPAT3D *skeleton = smASE_GetPhysique();
		bool found = szNodeName == nullptr;
		for (const auto &info : objects)
		{
			Priston::LegacyBinaryReader::Require(memchr(info.szNodeName, 0, sizeof(info.szNodeName)) != nullptr, "Unterminated pattern object name");
			Priston::LegacyBinaryReader::Require(info.ObjFilePoint >= 0 && static_cast<std::uint64_t>(info.ObjFilePoint) >= firstObject && info.Length >= static_cast<int>(sizeof(smOBJ3D_FILE32)), "Invalid pattern object range");
			reader.Seek(static_cast<std::uint64_t>(info.ObjFilePoint));
			reader.CheckBytes(info.Length);
			if (szNodeName && _stricmp(szNodeName, info.szNodeName) != 0)
			{
				continue;
			}
			std::unique_ptr<smOBJ3D> object(new smOBJ3D);
			Priston::LegacyBinaryReader::Require(object->LoadFile(file.handle, skeleton) > 0, "Invalid pattern object body");
			Priston::LegacyBinaryReader::Require(reader.Position() <= static_cast<std::uint64_t>(info.ObjFilePoint) + info.Length, "Object exceeds its declared range");
			for (int face = 0; face < object->nFace; ++face)
			{
				Priston::LegacyBinaryReader::Require(!smMaterialGroup || object->Face[face].v[3] < smMaterialGroup->MaterialCount, "Invalid object material index");
			}
			AddObject(object.release());
			found = true;
			if (szNodeName)
			{
				break;
			}
		}
		Priston::LegacyBinaryReader::Require(found, "Named pattern object was not found");
		if (!szNodeName)
		{
			LinkObject();
		}
		TmParent = skeleton;
		return TRUE;
	}
	catch (const std::exception &error)
	{
		Close();
		Init();
		Log::getInstance()->output(LOG_ERROR, "Pattern read failed (%s): %s", szFile, error.what());
		return FALSE;
	}
}


int smFindPatFile(char *szfile, char *FileExt)
{
	std::lock_guard<std::recursive_mutex> loadLock(Priston::LegacyLoadMutex());
	HANDLE	hFile;
	DWORD	dwAcess;

	smDFILE_HEADER	FileHeader;




	char *szFileName = smFindFile(szfile, FileExt);
	if(szFileName)

	{


		hFile = CreateFile(szFileName, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);



		ReadFile(hFile, &FileHeader, sizeof(smDFILE_HEADER), &dwAcess, NULL);


		CloseHandle(hFile);


		if(lstrcmp(FileHeader.szHeader, szSMDFileHeader) != 0)
		{
			return FALSE;
		}

		return TRUE;
	}

	return FALSE;
}
