#include "StdAfx.h"

#include "TerrainInternal.h"

#include "../Image/Image.h"
#include "TerrainBuilder.h"
#include "SceneScreenScale.h"
#include "../AILogic/AITypes.h"
#include "../AILogic/AILogic.h"
#include "../Scene/Scene.h"
#include "../Main/CameraTurn.h"
struct SLoadTerrain
{
	STerrainInfo info;
	int operator&( IStructureSaver &ss )
	{
		CSaverAccessor saver = &ss;
		saver.Add( 1, &info );
		return 0;
	}
};
void CTerrain::Init( ISingleton *pSingleton )
{
	pGFX = GetSingleton<IGFX>( pSingleton );
	pTM = GetSingleton<ITextureManager>( pSingleton );
	pStorage = GetSingleton<IDataStorage>( pSingleton );
}
void CTerrain::Clear()
{
	pTileset = 0;
	pCrosset = 0;
	pNoise = 0;
	/*
	for ( int i=0; i<nNumRoadTypes; ++i )
		roadsets[i] = 0;
	*/
	vismarker.Clear();
	aimarker.Clear();
	visibilities.clear();
	tilesetDesc.terrtypes.clear();
	tilesetDesc.tilemaps.clear();
	crossetDesc.crosses.clear();
	crossetDesc.tilemaps.clear();
	terrainInfo.patches.Clear();
	terrainInfo.tiles.Clear();
	terrainInfo.rivers.clear();
	terrainInfo.roads3.clear();
	patches.clear();
	bGridOn = false;
	vOldAnchor.Set( -1000000, -1000000, -1000000 );
}
float CTerrain::GetHeight( const CVec2 &vPos )
{
	CVec2 vPos2;
	Vis2AI( &vPos2, vPos.x, vPos.y );
	return AI2VisZ( GetSingleton<IAILogic>()->GetZ(vPos2) );
}
const CVec3 CalcNormale( int y, int x, const CArray2D<SVertexAltitude> &heights )
{
	const float fZ = heights[y][x].fHeight;
	const CVec3 v1( - fWorldCellSize, + fWorldCellSize, heights[y - 1][x - 1].fHeight - fZ );
	const CVec3 v2( 0               , + fWorldCellSize, heights[y - 1][x].fHeight - fZ );
	const CVec3 v3( + fWorldCellSize, 0               , heights[y][x + 1].fHeight - fZ );
	const CVec3 v4( + fWorldCellSize, - fWorldCellSize, heights[y + 1][x + 1].fHeight - fZ );
	const CVec3 v5( 0               , - fWorldCellSize, heights[y + 1][x].fHeight - fZ );
	const CVec3 v6( - fWorldCellSize, 0               , heights[y][x - 1].fHeight - fZ );
	CVec3 vNorm = ( v2 ^ v1 ) + (v3 ^ v2) + (v4 ^ v3) + (v5 ^ v4) + (v6 ^ v5) + (v1 ^ v6);
	::Normalize( &vNorm );
	return vNorm;
}
void CorrectUVMaps( std::vector<STileMapsDesc> &tilemaps, const float fW, const float fH )
{
	for ( std::vector<STileMapsDesc>::iterator it = tilemaps.begin(); it != tilemaps.end(); ++it )
	{
		if ( it->maps[0].v < it->maps[3].v ) 
		{
			it->maps[0].v += fH;
			it->maps[3].v -= fH;
		}
		else
		{
			it->maps[0].v -= fH;
			it->maps[3].v += fH;
		}
		it->maps[1].u -= fW;
		it->maps[2].u += fW;
	}
}
void CTerrain::LoadLocal( const std::string &szName, const STerrainInfo &_terrainInfo, bool bMinimizeRoadsets, bool bLoadTextures )
{
	Clear();
	szMapName = szName;
	vOldAnchor.Set( -1000000, -1000000, -1000000 );
	terrainInfo = _terrainInfo;
	terrainInfo.FillMinMaxHeights();
	// The shades read are the map's own, of the 2003 sun (ShadeForSun).
	bakedShades.clear();
	nShadedSun = 0;
	{
		CPtr<IDataStream> pStream = pStorage->OpenStream( NStr::Format("%s.xml", terrainInfo.szTilesetDesc.c_str()), STREAM_ACCESS_READ );
		CTreeAccessor tree = CreateDataTreeSaver( pStream, IDataTree::READ );
		tree.Add( "tileset", &tilesetDesc );		
	}
	{
		CPtr<IDataStream> pStream = pStorage->OpenStream( NStr::Format("%s.xml", terrainInfo.szCrossetDesc.c_str()), STREAM_ACCESS_READ );
		CTreeAccessor tree = CreateDataTreeSaver( pStream, IDataTree::READ );
		tree.Add( "crosset", &crossetDesc );
	}
	/**
	{
		CPtr<IDataStream> pStream = pStorage->OpenStream( NStr::Format("%s.xml", terrainInfo.szRoadsetDesc.c_str()), STREAM_ACCESS_READ );
		CTreeAccessor tree = CreateDataTreeSaver( pStream, IDataTree::READ );
		tree.Add( "roadset", &roadsetDesc );
	}
	/**/
	if ( bLoadTextures )
	{
		if ( terrainInfo.szNoise.empty() ) 
			terrainInfo.szNoise = "terrain\\sets\\1\\noise";
		pTileset = pTM->GetTexture( terrainInfo.szTilesetDesc.c_str() );
		nTilesetSizeX = pTileset->GetSizeX( 0 );
		nTilesetSizeY = pTileset->GetSizeY( 0 );

		pCrosset = pTM->GetTexture( terrainInfo.szCrossetDesc.c_str() );
		nCrossetSizeX = pCrosset->GetSizeX( 0 );
		nCrossetSizeY = pCrosset->GetSizeY( 0 );

		pNoise = pTM->GetTexture( terrainInfo.szNoise.c_str() );
		nNoiseSizeX = pNoise->GetSizeX( 0 );
		nNoiseSizeY = pNoise->GetSizeY( 0 );
	}
	if ( (terrainInfo.altitudes.GetBoundX() != terrainInfo.tiles.GetSizeX()) || (terrainInfo.altitudes.GetBoundY() != terrainInfo.tiles.GetSizeY()) )
	{
		terrainInfo.altitudes.SetSizes( terrainInfo.tiles.GetSizeX() + 1, terrainInfo.tiles.GetSizeY() + 1 );
		CVec3 vSunDir( GetGlobalVar("Scene.SunLight.Direction.X", 1.0f),
									 GetGlobalVar("Scene.SunLight.Direction.Y", 1.0f),
									 GetGlobalVar("Scene.SunLight.Direction.Z", -2.0f) );
		Normalize( &vSunDir );
		SVertexAltitude altitude;
		altitude.shade = BYTE( Clamp( -(vSunDir * V3_AXIS_Z), 0.6f, 1.0f ) * 255.0f );
		terrainInfo.altitudes.Set( altitude );
	}
	{
		float fTW = 1.0f / float( nTilesetSizeX );
		float fTH = 1.0f / float( nTilesetSizeY );
		float fCW = 1.0f / float( nCrossetSizeX );
		float fCH = 1.0f / float( nCrossetSizeY );
		CTRect<long> rcScreen = pGFX->GetScreenRect();
		if ( rcScreen.Width() <= 800 ) 
		{
			fTW = 2.0f / float( nTilesetSizeX );
			fTH = 2.0f / float( nTilesetSizeY );
			fCW = 2.0f / float( nCrossetSizeX );
			fCH = 2.0f / float( nCrossetSizeY );
		}
		CorrectUVMaps( tilesetDesc.tilemaps, fTW, fTH );
		CorrectUVMaps( crossetDesc.tilemaps, fCW, fCH );

		// Half-texel inset: the tileset and crosset are both atlases of tiles
		// looked up by index (MeshBuilders.cpp reads tileset.tilemaps[tile].maps
		// and crosset.tilemaps[cross].maps straight into the mesh's per-vertex
		// UVs), sampled at world scale NSceneScreenScale::GetGameplayScale --
		// fractional whenever the configured resolution differs from the
		// drawable. At a fractional scale a tile edge lands inside a screen
		// pixel, so the sample taken for that pixel can fall past the tile's
		// atlas cell into its neighbour: the one-pixel seam lattice measured at
		// scale 1.13 (36px across, 72px down; see
		// memory/blitzkrieg-measure-graphics-artefacts.md). The correction above
		// is a fixed, resolution-keyed margin left as-is for whatever it was
		// tuned for; this is an independent, additional half-atlas-texel pull-in
		// that keeps every sample inside its own cell at any scale, including a
		// magnified one. It is invisible at tile magnifications >= 1. The noise
		// texture bound alongside these (STerrainCurrMeshData::Draw) is excluded:
		// its UV is (world position)/(noise texture size), a continuously
		// tiling repeat rather than an atlas cell lookup, so there is no
		// neighbouring cell for it to bleed into.
		CorrectUVMaps( tilesetDesc.tilemaps, 0.5f / float( nTilesetSizeX ), 0.5f / float( nTilesetSizeY ) );
		CorrectUVMaps( crossetDesc.tilemaps, 0.5f / float( nCrossetSizeX ), 0.5f / float( nCrossetSizeY ) );
	}
	rivers.resize( terrainInfo.rivers.size() );
	for ( int i = 0; i != rivers.size(); ++i )
		rivers[i].Init( terrainInfo.rivers[i], this );
	roads.resize( terrainInfo.roads3.size() );
	for ( int i = 0; i != roads.size(); ++i )
		roads[i].Init( terrainInfo.roads3[i], this );
	std::sort( roads.begin(), roads.end() );
}
// The ground under the mission's sun (Main/SunTurn.h). A map holds a shade
// for every vertex, its normal lit by the 2003 sun; when the sun stands at
// another turn (a mission started under it, a save brought it back, the
// player's Remastered option that shows it changed) every vertex takes the
// shade NCameraTurn::TurnedShade gives it for that turn, and the patches are
// built anew. The turn 0 puts the map's own shades back; the editors, whose
// sun never turns, never come past the first line. The normal is the Map
// Editor's (CVertexAltitudeInfo::GetNormale: the six triangles round the
// vertex, the altitudes' rows running against world y), the sun the season's.
void CTerrain::ShadeForSun()
{
	const int nSun = NCameraTurn::SunTurn();
	if ( nSun == nShadedSun )
		return;
	STerrainInfo::TVertexAltitudeArray2D &altitudes = terrainInfo.altitudes;
	const int nSizeX = altitudes.GetSizeX(), nSizeY = altitudes.GetSizeY();
	if ( bakedShades.size() != nSizeX * nSizeY )
	{
		bakedShades.resize( nSizeX * nSizeY );
		for ( int y = 0; y < nSizeY; ++y )
		{
			for ( int x = 0; x < nSizeX; ++x )
				bakedShades[y * nSizeX + x] = altitudes[y][x].shade;
		}
	}
	const std::string szSun = std::string( "Scene.SunLight." ) + GetGlobalVar( "World.Season", "Summer" ) + ".Direction.";
	CVec3 vSun( GetGlobalVar( ( szSun + "X" ).c_str(), 1.0f ), GetGlobalVar( ( szSun + "Y" ).c_str(), 1.0f ), GetGlobalVar( ( szSun + "Z" ).c_str(), -2.0f ) );
	Normalize( &vSun );
	for ( int y = 0; y < nSizeY; ++y )
	{
		for ( int x = 0; x < nSizeX; ++x )
		{
			const float fZ = altitudes[y][x].fHeight;
			const bool bLeft = x == 0, bRight = x == nSizeX - 1, bFirst = y == 0, bLast = y == nSizeY - 1;
			const CVec3 v1( -fWorldCellSize, +fWorldCellSize, ( bLeft || bFirst ? fZ : altitudes[y - 1][x - 1].fHeight ) - fZ );
			const CVec3 v2( 0, +fWorldCellSize, ( bFirst ? fZ : altitudes[y - 1][x].fHeight ) - fZ );
			const CVec3 v3( +fWorldCellSize, 0, ( bRight ? fZ : altitudes[y][x + 1].fHeight ) - fZ );
			const CVec3 v4( +fWorldCellSize, -fWorldCellSize, ( bRight || bLast ? fZ : altitudes[y + 1][x + 1].fHeight ) - fZ );
			const CVec3 v5( 0, -fWorldCellSize, ( bLast ? fZ : altitudes[y + 1][x].fHeight ) - fZ );
			const CVec3 v6( -fWorldCellSize, 0, ( bLeft ? fZ : altitudes[y][x - 1].fHeight ) - fZ );
			CVec3 vNormal = ( v2 ^ v1 ) + ( v3 ^ v2 ) + ( v4 ^ v3 ) + ( v5 ^ v4 ) + ( v6 ^ v5 ) + ( v1 ^ v6 );
			const int nBaked = bakedShades[y * nSizeX + x];
			altitudes[y][x].shade = Normalize( &vNormal ) ? BYTE( NCameraTurn::TurnedShade( nBaked, vNormal.x, vNormal.y, vNormal.z, vSun.x, vSun.y, vSun.z, nSun ) ) : BYTE( nBaked );
		}
	}
	nShadedSun = nSun;
	ResetPosition();
}
bool CTerrain::Load( const char *pszName, const STerrainInfo &_terrainInfo )
{
	LoadLocal( pszName, _terrainInfo, false, true );
	GetSingleton<IScene>()->InitTerrainSound( this );
	return true;
}
void CTerrain::SetMarker( const CTPoint<int> *pPoints, int nNumPoints )
{
	vismarker.info.resize( nNumPoints );
	if ( nNumPoints > 0 )
	{
		const int nNumTiles = nNumPoints;
		std::copy( pPoints, pPoints + nNumPoints, vismarker.info.begin() );
		vismarker.vertices.resize( nNumTiles * 4 );
		vismarker.indices.resize( nNumTiles * 6 );
	}
	else
		vismarker.Clear();
}
void CTerrain::SetAIMarker( SAIPassabilityInfo *infos, int nNumPoints )
{
	aimarker.info.resize( nNumPoints );
	if ( nNumPoints > 0 )
	{
		const int nNumTiles = nNumPoints;
		memcpy( &(aimarker.info[0]), infos, nNumPoints * sizeof(SAIPassabilityInfo) );
		aimarker.vertices.resize( nNumTiles * 4 );
		aimarker.indices.resize( nNumTiles * 6 );
	}
	else
		aimarker.Clear();
}
void CTerrain::SetWarFog( SAIVisInfo *vises, int nNumVises )
{
	visibilities.clear();
	visibilities.reserve( nNumVises );
	for ( const SAIVisInfo *pVis = vises; pVis != vises + nNumVises; ++pVis )
	{
		const DWORD y = DWORD( terrainInfo.tiles.GetSizeY() - int(pVis->y) - 1 );
		const DWORD key = ( y << 16 ) | DWORD( pVis->x );
		visibilities[key] = DWORD( pVis->vis );
	}
	/*
	for ( int i = 0; i < nNumVises; ++i )
	{
		const DWORD y = DWORD( terrainInfo.tiles.GetSizeY() - int(vises[i].y) - 1 );
		const DWORD key = ( y << 16 ) | DWORD( vises[i].x );
		visibilities[key] = vises[i].vis;
	}
	*/
	MoveWarFog();
}
SGroundTurn groundTurn = { false, 0, 0, 0, 0, { 0, 1, 2, 3 } };
// The pixel a turned view lays the map's corner on, the patches being laid
// from it. The 2003 view cuts the corner's place to its pixel (int), whose
// float error falls either side of the whole pixel the snapped camera puts it
// on. A half turn reflects the screen about its middle (the corner's places
// at steps 0 and 2 add up to the screen's size), so its pixel is the one the
// 2003 view's cut gives, reflected: nScreen - 1 less that cut, which the same
// place reflected back reproduces, error and all. Cut on its own, the ground
// stood a pixel off its objects at some window sizes and not others (S07:
// 1024 x 768 at the half turn, measured by camera-turn-ground-game-reads-it).
// A quarter turn keeps the cut: its tiles show their pictures drawn for the
// screen, and no offset of a pixel measured better there.
static int GroundPixel( const float fPlace, const int nScreen )
{
	if ( NCameraTurn::Step() != 2 )
		return int( fPlace );
	return nScreen - 1 - int( nScreen - fPlace );
}
void UpdateGroundTurn( const SHMatrix &matTransform, const CVec3 &vO, const CVec3 &vScreenO )
{
	groundTurn.bTurned = NCameraTurn::Step() != 0;
	for ( int i = 0; i < 4; ++i )
		groundTurn.nMaps[i] = i;
	if ( !groundTurn.bTurned )
		return;
	// A quarter turn maps the tile grid onto itself, so a tile's steps are whole
	// pixels as at 45 degrees; rounding keeps the float error of the turned view
	// from opening seams between tiles.
	CVec3 vCol, vRow;
	matTransform.RotateHVector( &vCol, vO + CVec3( fWorldCellSize, 0, 0 ) );
	matTransform.RotateHVector( &vRow, vO + CVec3( 0, -fWorldCellSize, 0 ) );
	groundTurn.fColX = floor( vCol.x - vScreenO.x + 0.5f );
	groundTurn.fColY = floor( vCol.y - vScreenO.y + 0.5f );
	groundTurn.fRowX = floor( vRow.x - vScreenO.x + 0.5f );
	groundTurn.fRowY = floor( vRow.y - vScreenO.y + 0.5f );
	if ( ( NCameraTurn::Step() & 1 ) == 0 )
		return;
	// The tile corners at the screen's top, right, left and bottom show the
	// picture's (a half turn keeps the ground's mapping: it turns the screen alike).
	float fX[4], fY[4];
	for ( int c = 0; c < 4; ++c )
	{
		fX[c] = ( c & 1 ) * groundTurn.fColX + ( c >> 1 ) * groundTurn.fRowX;
		fY[c] = ( c & 1 ) * groundTurn.fColY + ( c >> 1 ) * groundTurn.fRowY;
	}
	for ( int c = 0; c < 4; ++c )
	{
		if ( fY[c] <= Min( Min( fY[0], fY[1] ), Min( fY[2], fY[3] ) ) )
			groundTurn.nMaps[c] = 0;
		else if ( fY[c] >= Max( Max( fY[0], fY[1] ), Max( fY[2], fY[3] ) ) )
			groundTurn.nMaps[c] = 3;
		else
			groundTurn.nMaps[c] = fX[c] > ( fX[0] + fX[1] + fX[2] + fX[3] ) / 4 ? 1 : 2;
	}
}
static CMatrixStack<4> mstack;
void CTerrain::MovePatches()
{
	mstack.Set( pGFX->GetViewportMatrix() );
	mstack.Push( pGFX->GetProjectionMatrix() );
	mstack.Push( pGFX->GetViewMatrix() );
	SHMatrix matTransform = mstack();
	const float fPatchSize = fWorldCellSize * STerrainPatchInfo::nSizeX;
	const CVec3 vO( 0, fPatchSize * terrainInfo.patches.GetSizeY(), 0 );
	CVec3 vScreenO;											// screen space position of the terrain's origin
	matTransform.RotateHVector( &vScreenO, vO );
	const int nPatchHalfAxisX = fCellSizeX * STerrainPatchInfo::nSizeX;
	const int nPatchHalfAxisY = fCellSizeY * STerrainPatchInfo::nSizeY;
	UpdateGroundTurn( matTransform, vO, vScreenO );
	const RECT rcScreen = pGFX->GetScreenRect();
	const int nScreenX = rcScreen.right - rcScreen.left, nScreenY = rcScreen.bottom - rcScreen.top;
	for ( CPatchesList::iterator it = patches.begin(); it != patches.end(); ++it )
	{
		int nX = int( vScreenO.x ) + (it->nX - it->nY)*nPatchHalfAxisX;
		int nY = int( vScreenO.y ) + (it->nX + it->nY)*nPatchHalfAxisY;
		if ( groundTurn.bTurned )
		{
			nX = GroundPixel( vScreenO.x, nScreenX ) + int( ( it->nX*groundTurn.fColX + it->nY*groundTurn.fRowX ) * STerrainPatchInfo::nSizeX );
			nY = GroundPixel( vScreenO.y, nScreenY ) + int( ( it->nX*groundTurn.fColY + it->nY*groundTurn.fRowY ) * STerrainPatchInfo::nSizeY );
		}
		MovePatch( nX, nY, terrainInfo.patches[it->nY][it->nX], &(*it) );
	}
	ReBuildMeshes();
}
void CTerrain::MoveWarFog()
{
	mstack.Set( pGFX->GetViewportMatrix() );
	mstack.Push( pGFX->GetProjectionMatrix() );
	mstack.Push( pGFX->GetViewMatrix() );
	SHMatrix matTransform = mstack();
	const float fPatchSize = fWorldCellSize * STerrainPatchInfo::nSizeX;
	const CVec3 vO( 0, fPatchSize * terrainInfo.patches.GetSizeY(), 0 );
	CVec3 vScreenO;											// screen space position of the terrain's origin
	matTransform.RotateHVector( &vScreenO, vO );
	const int nPatchHalfAxisX = fCellSizeX * STerrainPatchInfo::nSizeX;
	const int nPatchHalfAxisY = fCellSizeY * STerrainPatchInfo::nSizeY;
	UpdateGroundTurn( matTransform, vO, vScreenO );
	const RECT rcScreen = pGFX->GetScreenRect();
	const int nScreenX = rcScreen.right - rcScreen.left, nScreenY = rcScreen.bottom - rcScreen.top;
	for ( CPatchesList::iterator it = patches.begin(); it != patches.end(); ++it )
	{
		int nX = int( vScreenO.x ) + (it->nX - it->nY)*nPatchHalfAxisX;
		int nY = int( vScreenO.y ) + (it->nX + it->nY)*nPatchHalfAxisY;
		if ( groundTurn.bTurned )
		{
			nX = GroundPixel( vScreenO.x, nScreenX ) + int( ( it->nX*groundTurn.fColX + it->nY*groundTurn.fRowX ) * STerrainPatchInfo::nSizeX );
			nY = GroundPixel( vScreenO.y, nScreenY ) + int( ( it->nX*groundTurn.fColY + it->nY*groundTurn.fRowY ) * STerrainPatchInfo::nSizeY );
		}
		MoveWarFogPatch( nX, nY, &(*it) );
	}
}
void CTerrain::CreatePatch( const STerrainPatchInfo &patch, STerrainPatch *pPatch )
{
}
void CTerrain::MovePatch( int nX, int nY, const STerrainPatchInfo &patch, STerrainPatch *pPatch )
{
	const float fTilesetSizeX = pTileset->GetSizeX( 0 );
	const float fTilesetSizeY = pTileset->GetSizeY( 0 );
	const float fCrossetSizeX = pCrosset->GetSizeX( 0 );
	const float fCrossetSizeY = pCrosset->GetSizeY( 0 );
	// The cross pass samples linearly exactly at a fractional world zoom
	// (GraphicsEngineGpu SetTexture, effect 100), so the mask UVs inset
	// exactly then too - one predicate on both sides.
	const bool bFractionalScale = fabsf( NSceneScreenScale::GetGameplayScale( pGFX->GetScreenRect() )
		- floorf( NSceneScreenScale::GetGameplayScale( pGFX->GetScreenRect() ) + 0.5f ) ) > 0.001f;
	CreateTiles( nX, nY, patch, terrainInfo, tilesetDesc, nNoiseSizeX, nNoiseSizeY, pPatch );
	CreateCrosses( nX, nY, patch, terrainInfo, tilesetDesc, crossetDesc, nNoiseSizeX, nNoiseSizeY, pPatch,
		fCrossetSizeX, fCrossetSizeY, bFractionalScale );
	MoveWarFogPatch( nX, nY, pPatch );
}
void CTerrain::MoveWarFogPatch( int nX, int nY, STerrainPatch *pPatch )
{
	CreateWarFog( nX, nY, pPatch->nX * STerrainPatchInfo::nSizeX, pPatch->nY * STerrainPatchInfo::nSizeY, 
		            visibilities, terrainInfo, pPatch );
}
inline const DWORD GetFlags( const float x1, const float y1, const float x2, const float y2, const float x, const float y )
{
	const float t1 = x - x1, t2 = y - y1, t3 = x2 - x - 1.0f, t4 = y2 - y - 1.0f;
	return (  FP_BITS_CONST(t1) >> 31 ) |
				 (( FP_BITS_CONST(t2) >> 30 ) & 2 ) |
				 (( FP_BITS_CONST(t3) >> 29 ) & 4 ) |
				 (( FP_BITS_CONST(t4) >> 28 ) & 8 );
}
inline const DWORD CheckForRect( const CTRect<float> &rect, const float x, const float y )
{
	return GetFlags( rect.x1, rect.y1, rect.x2, rect.y2, x, y );
}
template <class TVertex>
void AddVertices( const std::vector<TVertex> &src, std::vector<TVertex> &dst,
								  std::vector<WORD> &indices, const CTRect<float> &rcScreen, float fScale )
{
	for ( typename std::vector<TVertex>::const_iterator vertex = src.begin(); vertex != src.end(); vertex += 4 )
	{
		const TVertex &v0 = *vertex;
		const TVertex &v1 = *(vertex + 1);
		const TVertex &v2 = *(vertex + 2);
		const TVertex &v3 = *(vertex + 3);
#ifndef _USE_HWTL
		TVertex vScaled0 = v0;
		TVertex vScaled1 = v1;
		TVertex vScaled2 = v2;
		TVertex vScaled3 = v3;
		// fScale is computed once per rebuild (CTerrain::ReBuildMeshes), not
		// re-derived here per vertex -- GetGameplayScale does two GetGlobalVar
		// hash lookups, which measurably added up over a whole terrain rebuild.
		NSceneScreenScale::ScaleGameplayScreenVertex( &vScaled0, rcScreen, fScale );
		NSceneScreenScale::ScaleGameplayScreenVertex( &vScaled1, rcScreen, fScale );
		NSceneScreenScale::ScaleGameplayScreenVertex( &vScaled2, rcScreen, fScale );
		NSceneScreenScale::ScaleGameplayScreenVertex( &vScaled3, rcScreen, fScale );
		const TVertex &vDraw0 = vScaled0;
		const TVertex &vDraw1 = vScaled1;
		const TVertex &vDraw2 = vScaled2;
		const TVertex &vDraw3 = vScaled3;
#else
		const TVertex &vDraw0 = v0;
		const TVertex &vDraw1 = v1;
		const TVertex &vDraw2 = v2;
		const TVertex &vDraw3 = v3;
#endif
		// The tile's box: its left, right, top and bottom corners are vertices
		// 2, 1, 0 and 3 at 45 degrees; a quarter turn of the camera permutes them.
		float fLeft = vDraw2.x, fRight = vDraw1.x, fTop = vDraw0.y, fBottom = vDraw3.y;
		if ( groundTurn.bTurned )
		{
			fLeft = Min( Min( vDraw0.x, vDraw1.x ), Min( vDraw2.x, vDraw3.x ) );
			fRight = Max( Max( vDraw0.x, vDraw1.x ), Max( vDraw2.x, vDraw3.x ) );
			fTop = Min( Min( vDraw0.y, vDraw1.y ), Min( vDraw2.y, vDraw3.y ) );
			fBottom = Max( Max( vDraw0.y, vDraw1.y ), Max( vDraw2.y, vDraw3.y ) );
		}
		const DWORD dwPoint0 = CheckForRect( rcScreen, fLeft, fTop );
		const DWORD dwPoint1 = CheckForRect( rcScreen, fRight, fTop );
		const DWORD dwPoint2 = CheckForRect( rcScreen, fLeft, fBottom );
		const DWORD dwPoint3 = CheckForRect( rcScreen, fRight, fBottom );
		if ( (dwPoint0 & dwPoint1 & dwPoint2 & dwPoint3) != 0 ) 
			continue;
		const int nNumVertices = dst.size();
		dst.push_back( vDraw0 );
		dst.push_back( vDraw1 );
		dst.push_back( vDraw2 );
		dst.push_back( vDraw3 );
		indices.push_back( nNumVertices + 0 );
		indices.push_back( nNumVertices + 2 );
		indices.push_back( nNumVertices + 1 );
		indices.push_back( nNumVertices + 1 );
		indices.push_back( nNumVertices + 2 );
		indices.push_back( nNumVertices + 3 );
	}
}
void CountLayerCrosses( std::vector<int> &counts, const std::vector<STerrainPatch::CVertex1List> &layers )
{
	counts.resize( Max(counts.size(), layers.size()) );
	for ( int i = 0; i != layers.size(); ++i )
		counts[i] += layers[i].size();
}
void CTerrain::ReBuildMeshes()
{
	int nNumMainVerts1 = 0, nNumMainVerts2 = 0, nNumBaseCrosses = 0, nNumNoises = 0, nNumLayers = 0;
	std::vector<int> nNumLayerCrosses, nNumLayerNoises;
	for ( CPatchesList::iterator it = patches.begin(); it != patches.end(); ++it )
	{
		nNumMainVerts1 += it->mainverts1.size();
		nNumMainVerts2 += it->mainverts2.size();
		nNumBaseCrosses += it->basecrossverts.size();
		nNumNoises += it->noiseverts.size();
		CountLayerCrosses( nNumLayerCrosses, it->layercrossverts );
		CountLayerCrosses( nNumLayerNoises, it->layernoiseverts );
		nNumLayers = Max( nNumLayers, int(it->layercrossverts.size()) );
	}
	mshCurrent.mshNoiseTiles.Reserve( nNumMainVerts1, nNumMainVerts1/4*6 );
	mshCurrent.mshNoNoiseTiles.Reserve( nNumMainVerts2, nNumMainVerts2/4*6 );
	mshCurrent.mshBaseCrosses.Reserve( nNumBaseCrosses, nNumBaseCrosses/4*6 );
	mshCurrent.mshNoises.Reserve( nNumNoises, nNumNoises/4*6 );
	mshCurrent.mshCrossLayers.clear();
	mshCurrent.mshCrossLayers.resize( nNumLayers );
	for ( int i = 0; i != nNumLayers; ++i )
	{
		mshCurrent.mshCrossLayers[i].mshCrosses.Reserve( nNumLayerCrosses[i], nNumLayerCrosses[i]/4*6 );
		mshCurrent.mshCrossLayers[i].mshNoises.Reserve( nNumLayerNoises[i], nNumLayerNoises[i]/4*6 );
	}
	const CTRect<float> rcScreen = pGFX->GetScreenRect();
	// Computed once for the whole rebuild -- see the comment in AddVertices.
	const float fScale = NSceneScreenScale::GetGameplayScale( rcScreen );
	for ( CPatchesList::iterator it = patches.begin(); it != patches.end(); ++it )
	{
		AddVertices( it->mainverts1, mshCurrent.mshNoiseTiles.vertices, mshCurrent.mshNoiseTiles.indices, rcScreen, fScale );
		AddVertices( it->mainverts2, mshCurrent.mshNoNoiseTiles.vertices, mshCurrent.mshNoNoiseTiles.indices, rcScreen, fScale );
		AddVertices( it->basecrossverts, mshCurrent.mshBaseCrosses.vertices, mshCurrent.mshBaseCrosses.indices, rcScreen, fScale );
		AddVertices( it->noiseverts, mshCurrent.mshNoises.vertices, mshCurrent.mshNoises.indices, rcScreen, fScale );
		const int nNumLocalLayers = it->layercrossverts.size();
		for ( int i = 0; i != nNumLocalLayers; ++i )
		{
			AddVertices( it->layercrossverts[i], mshCurrent.mshCrossLayers[i].mshCrosses.vertices, mshCurrent.mshCrossLayers[i].mshCrosses.indices, rcScreen, fScale );
			AddVertices( it->layernoiseverts[i], mshCurrent.mshCrossLayers[i].mshNoises.vertices, mshCurrent.mshCrossLayers[i].mshNoises.indices, rcScreen, fScale );
		}
	}
}
void CTerrain::ReservePatchesData()
{
	std::vector<int> numLayerCrosses;
	const int nNumPatches = patches.size();
	const int nNumTilesInPatch = STerrainPatchInfo::nSizeX * STerrainPatchInfo::nSizeY;
	int nNumBaseCrosses = 0, nNumNoises = 0, nNumLayers = 0;
	for ( CPatchesList::const_iterator it = patches.begin(); it != patches.end(); ++it )
	{
		const STerrainPatchInfo &patch = terrainInfo.patches[it->nY][it->nX];
		nNumBaseCrosses += patch.basecrosses.size();
		nNumNoises += patch.noisecrosses.size();
		const int nNumLayerCrosses = patch.layercrosses.size();
		if ( nNumLayers < nNumLayerCrosses ) 
		{
			nNumLayers = nNumLayerCrosses;
			numLayerCrosses.resize( nNumLayerCrosses );
		}
		for ( int nLayer = 0; nLayer < nNumLayerCrosses; ++nLayer ) 
			numLayerCrosses[nLayer] += patch.layercrosses[nLayer].size();
	}
	mshCurrent.mshNoiseTiles.Reserve( nNumPatches * nNumTilesInPatch*4, nNumPatches * nNumTilesInPatch*6 );
	mshCurrent.mshNoNoiseTiles.Reserve( nNumPatches * nNumTilesInPatch*4, nNumPatches * nNumTilesInPatch*6 );
	mshCurrent.mshBaseCrosses.Reserve( nNumPatches * nNumBaseCrosses*4, nNumPatches * nNumBaseCrosses*6 );
	mshCurrent.mshNoises.Reserve( nNumPatches * nNumNoises*4, nNumPatches * nNumNoises*6 );
	mshCurrent.mshCrossLayers.clear();
	mshCurrent.mshCrossLayers.resize( nNumLayers );
	for ( int i = 0; i != nNumLayers; ++i )
	{
		mshCurrent.mshCrossLayers[i].mshCrosses.Reserve( nNumPatches * numLayerCrosses[i]*4, nNumPatches * numLayerCrosses[i]*6 );
		mshCurrent.mshCrossLayers[i].mshNoises.Reserve( nNumPatches * numLayerCrosses[i]*4, nNumPatches * numLayerCrosses[i]*6 );
	}
}
int CTerrain::operator&( IStructureSaver &ss )
{
	CSaverAccessor saver = &ss;
	if ( saver.IsReading() )
		Init( GetSingletonGlobal() );
	saver.Add( 1, &szMapName );
	saver.Add( 2, &nTilesetSizeX );
	saver.Add( 3, &nTilesetSizeY );
	saver.Add( 4, &nCrossetSizeX );
	saver.Add( 5, &nCrossetSizeY );
	saver.Add( 6, &nNoiseSizeX );
	saver.Add( 7, &nNoiseSizeY );
	if ( saver.IsReading() )
	{
		SLoadTerrain loadTerrain;
		{
			IDataStorage *pStorage = GetSingleton<IDataStorage>();
			if ( CPtr<IDataStream> pStream = pStorage->OpenStream((szMapName + ".xml").c_str(), STREAM_ACCESS_READ) )
			{
				CTreeAccessor tree = CreateDataTreeSaver( pStream, IDataTree::READ );
				tree.Add( "Terrain", &loadTerrain.info );
			}
			else if ( CPtr<IDataStream> pStream = pStorage->OpenStream((szMapName + ".bzm").c_str(), STREAM_ACCESS_READ) )
			{
				CPtr<IStructureSaver> pSaver = CreateStructureSaver( pStream, IStructureSaver::READ );
				CSaverAccessor saver = pSaver;
				saver.Add( 1, &loadTerrain );
			}
			else
			{
				NI_ASSERT_TF( false, NStr::Format("Can't open stream \"%s\" to read map", szMapName.c_str()), return false );
			}
		}
		LoadLocal( szMapName.c_str(), loadTerrain.info, true, false );
		vOldAnchor.Set( -1000000, -1000000, 0 );
	}
	saver.Add( 8, &bGridOn );
	saver.Add( 9, &bEnableNoise );
	saver.Add( 11, &pTileset );
	saver.Add( 12, &pCrosset );
	saver.Add( 13, &pNoise );
	saver.Add( 16, &collectedInfo );
	saver.Add( 17, &roadPatches );
	saver.Add( 18, &rivers );
	saver.Add( 19, &roads );
	saver.Add( 20, &visibilities );
	if ( saver.IsReading() ) 
	{
		/*
		for ( int i = 0; i < roads.size(); ++i )
			roads[i].BuildLayers();
		for ( int i = 0; i < rivers.size(); ++i )
			rivers[i].BuildLayers();
		*/
	}
	return 0;
}
