#include "StdAfx.h"

#include "Builders.h"

#include "../AILogic/AITypes.h"
#include "TerrainInternal.h"
const float fHeightCoeff = 0.86602540378444f;// cos( ToRadian(30.0f) );
// A tile corner (column j + dj, row i + di) on the screen: the 2003 offsets of
// the 45 degree view, or the turned view's steps (groundTurn, TerrainInternal.h).
#define TURNED_X( dj, di ) ( fX + (j + (dj))*groundTurn.fColX + (i + (di))*groundTurn.fRowX )
#define TURNED_Y( dj, di ) ( fY + (j + (dj))*groundTurn.fColY + (i + (di))*groundTurn.fRowY )
#define MAKE_COORD_X1 ( groundTurn.bTurned ? TURNED_X( 0, 0 ) : fX + (j - i)*fCellSizeX )
#define MAKE_COORD_Y1 ( ( groundTurn.bTurned ? TURNED_Y( 0, 0 ) : fY + (j + i)*fCellSizeY ) - heights[nMapY][nMapX].fHeight*fHeightCoeff )

#define MAKE_COORD_X2 ( groundTurn.bTurned ? TURNED_X( 1, 0 ) : fX + (j - i + 1)*fCellSizeX )
#define MAKE_COORD_Y2 ( ( groundTurn.bTurned ? TURNED_Y( 1, 0 ) : fY + (j + i + 1)*fCellSizeY ) - heights[nMapY][nMapX1].fHeight*fHeightCoeff )

#define MAKE_COORD_X3 ( groundTurn.bTurned ? TURNED_X( 0, 1 ) : fX + (j - i - 1)*fCellSizeX )
#define MAKE_COORD_Y3 ( ( groundTurn.bTurned ? TURNED_Y( 0, 1 ) : fY + (j + i + 1)*fCellSizeY ) - heights[nMapY1][nMapX].fHeight*fHeightCoeff )

#define MAKE_COORD_X4 ( groundTurn.bTurned ? TURNED_X( 1, 1 ) : fX + (j - i)*fCellSizeX )
#define MAKE_COORD_Y4 ( ( groundTurn.bTurned ? TURNED_Y( 1, 1 ) : fY + (j + i + 2)*fCellSizeY ) - heights[nMapY1][nMapX1].fHeight*fHeightCoeff )
// A tile corner's point of its picture (groundTurn.nMaps, TerrainInternal.h).
#define TILE_MAP( c ) maps[groundTurn.nMaps[c]]
#define MAKE_NOISE_X1 ( fPosX*fNoiseRcprX )
#define MAKE_NOISE_Y1 ( fPosY*fNoiseRcprY )

#define MAKE_NOISE_X2 ( (fPosX + fTileSize)*fNoiseRcprX )
#define MAKE_NOISE_Y2 ( fPosY*fNoiseRcprY )

#define MAKE_NOISE_X3 ( fPosX*fNoiseRcprX )
#define MAKE_NOISE_Y3 ( (fPosY + fTileSize)*fNoiseRcprY )

#define MAKE_NOISE_X4 ( (fPosX + fTileSize)*fNoiseRcprX )
#define MAKE_NOISE_Y4 ( (fPosY + fTileSize)*fNoiseRcprY )
template <class TVertex>
void Reserve( std::vector<TVertex> &vertices, const int nReserveSize )
{
	vertices.clear();
	vertices.reserve( nReserveSize );
}
template <class TVertex>
TVertex* ResizeToAdd( std::vector<TVertex> &vertices, const int nReSize )
{
	const int nNumVertices = vertices.size();
	vertices.resize( nNumVertices + nReSize );
	return &( vertices[nNumVertices] );
}
void CreateTiles( const float fX, const float fY, 
								  const STerrainPatchInfo &patch, const STerrainInfo &info, const STilesetDesc &tileset, 
									const float fNoiseSizeX, const float fNoiseSizeY, struct STerrainPatch *pPatch )
{
	const CArray2D<SMainTileInfo> &tiles = info.tiles;
	const CArray2D<SVertexAltitude> &heights = info.altitudes;
	const float fStartX = patch.nStartX * STerrainPatchInfo::nSizeX;
	// fPosY built on fStartX in the original source, leaving fStartY computed
	// and unused. The noise texture's V then came from the patch's column
	// rather than its row, so the pattern jumped at every patch boundary and
	// drew a thin line along it -- one grid of them, fixed in screen space,
	// coming and going as the patch grid shifted under a scroll. The war fog
	// covered it, which is why it only ever showed with the fog off.
	const float fStartY = patch.nStartY * STerrainPatchInfo::nSizeY;
	const float fTileSize = 32;
	const float fNoiseRcprX = 1.0f / fNoiseSizeX;
	const float fNoiseRcprY = 1.0f / fNoiseSizeY;
	Reserve( pPatch->mainverts1, STerrainPatchInfo::nSizeX*STerrainPatchInfo::nSizeY*4 );
	Reserve( pPatch->mainverts2, STerrainPatchInfo::nSizeX*STerrainPatchInfo::nSizeY*4 );
	for ( int i=0; i<STerrainPatchInfo::nSizeY; ++i )
	{
		const float fPosY = ( fStartY + i ) * fTileSize;
		const int nMapY = patch.nStartY + i;
		const int nMapY1 = nMapY + 1;
		for ( int j=0; j<STerrainPatchInfo::nSizeX; ++j )
		{
			const float fPosX = ( fStartX + j ) * fTileSize;
			const int nMapX = patch.nStartX + j;
			const int nMapX1 = nMapX + 1;
			const int nTileMapsIndex = tiles[nMapY][nMapX].tile;
			const CVec2 *maps = tileset.tilemaps[nTileMapsIndex].maps;

			if ( tiles[nMapY][nMapX].noise == 1 ) 
			{
				STerrainPatch::SVertex1 *pVerts = ResizeToAdd( pPatch->mainverts1, 4 );
				pVerts->Setup( MAKE_COORD_X1, MAKE_COORD_Y1, 1, 1, MakeShade(heights[nMapY][nMapX].shade), 
											 TILE_MAP( 0 ).u, TILE_MAP( 0 ).v, MAKE_NOISE_X1, MAKE_NOISE_Y1 );
				++pVerts;
				pVerts->Setup( MAKE_COORD_X2, MAKE_COORD_Y2, 1, 1, MakeShade(heights[nMapY][nMapX1].shade), 
											 TILE_MAP( 1 ).u, TILE_MAP( 1 ).v, MAKE_NOISE_X2, MAKE_NOISE_Y2 );
				++pVerts;
				pVerts->Setup( MAKE_COORD_X3, MAKE_COORD_Y3, 1, 1, MakeShade(heights[nMapY1][nMapX].shade), 
											 TILE_MAP( 2 ).u, TILE_MAP( 2 ).v, MAKE_NOISE_X3, MAKE_NOISE_Y3 );
				++pVerts;
				pVerts->Setup( MAKE_COORD_X4, MAKE_COORD_Y4, 1, 1, MakeShade(heights[nMapY1][nMapX1].shade), 
											 TILE_MAP( 3 ).u, TILE_MAP( 3 ).v, MAKE_NOISE_X4, MAKE_NOISE_Y4 );
				++pVerts;
			}
			else
			{
				STerrainPatch::SVertex2 *pVerts = ResizeToAdd( pPatch->mainverts2, 4 );
				pVerts->Setup( MAKE_COORD_X1, MAKE_COORD_Y1, 1, 1, 
											 MakeShade(heights[nMapY][nMapX].shade), 0xff000000, 
											 TILE_MAP( 0 ).u, TILE_MAP( 0 ).v );
				++pVerts;
				pVerts->Setup( MAKE_COORD_X2, MAKE_COORD_Y2, 1, 1, 
											 MakeShade(heights[nMapY][nMapX1].shade), 0xff000000,
											 TILE_MAP( 1 ).u, TILE_MAP( 1 ).v );
				++pVerts;
				pVerts->Setup( MAKE_COORD_X3, MAKE_COORD_Y3, 1, 1, 
											 MakeShade(heights[nMapY1][nMapX].shade), 0xff000000,
											 TILE_MAP( 2 ).u, TILE_MAP( 2 ).v );
				++pVerts;
				pVerts->Setup( MAKE_COORD_X4, MAKE_COORD_Y4, 1, 1, 
											 MakeShade(heights[nMapY1][nMapX1].shade), 0xff000000,
											 TILE_MAP( 3 ).u, TILE_MAP( 3 ).v );
				++pVerts;
			}
		}
	}
}
// One mask-cell corner UV moved half a texel toward the cell centre (the
// centre of the four corner maps), for the linear-sampled cross pass.
static CVec2 InsetMaskUV( const CVec2 *maps, int k, float insU, float insV )
{
	const float cU = 0.25f * ( maps[0].x + maps[1].x + maps[2].x + maps[3].x );
	const float cV = 0.25f * ( maps[0].y + maps[1].y + maps[2].y + maps[3].y );
	return CVec2( maps[k].x + ( cU > maps[k].x ? insU : -insU ),
				  maps[k].y + ( cV > maps[k].y ? insV : -insV ) );
}
void CreateCrosses( const float fX, const float fY, const STerrainPatchInfo &patch, const STerrainInfo &info,
									  const STilesetDesc &tileset, const SCrossetDesc &crosset, 
										const float fNoiseSizeX, const float fNoiseSizeY, struct STerrainPatch *pPatch,
										const float fCrossetSizeX, const float fCrossetSizeY, const bool bFractionalScale )
{
	if ( !patch.HasCrosses() )
		return;
	const CArray2D<SMainTileInfo> &tiles = info.tiles;
	const CArray2D<SVertexAltitude> &heights = info.altitudes;
	const float fStartX = patch.nStartX * STerrainPatchInfo::nSizeX;
	const float fStartY = patch.nStartY * STerrainPatchInfo::nSizeY;
	const float fTileSize = 32;
	const float fNoiseRcprX = 1.0f / fNoiseSizeX;
	const float fNoiseRcprY = 1.0f / fNoiseSizeY;
	// The mask UVs inset half a texel toward the cell centre when the pass
	// samples linearly (a fractional world zoom; SetTexture keys the filter
	// and this build keys the inset on the same predicate), so a filtered
	// tap cannot reach the neighbouring mask cell - the bleed that pinned
	// effect 100 to point sampling. At whole zooms the inset is zero and
	// the point filter samples the texel centres as before.
	const float fInsU = bFractionalScale ? 0.5f / fCrossetSizeX : 0.0f;
	const float fInsV = bFractionalScale ? 0.5f / fCrossetSizeY : 0.0f;
	Reserve( pPatch->basecrossverts, patch.basecrosses.size()*4 );
	for ( STerrainPatchInfo::CCrossesList::const_iterator it = patch.basecrosses.begin(); it != patch.basecrosses.end(); ++it )
	{
		const int i = it->y, j = it->x;
		const int nMapY = patch.nStartY + i;
		const int nMapY1 = nMapY + 1;
		const int nMapX = patch.nStartX + j;
		const int nMapX1 = nMapX + 1;
		const CVec2 *maps = tileset.tilemaps[it->tile].maps;
		const CVec2 *maskmaps = crosset.tilemaps[it->cross].maps;
		CVec2 masks[4];
		for ( int nCorner = 0; nCorner < 4; ++nCorner )
			masks[nCorner] = InsetMaskUV( maskmaps, nCorner, fInsU, fInsV );
		STerrainPatch::SVertex1 *pVerts = ResizeToAdd( pPatch->basecrossverts, 4 );
		pVerts->Setup( MAKE_COORD_X1, MAKE_COORD_Y1, 1, 1, MakeShade(heights[nMapY][nMapX].shade), 
									 TILE_MAP( 0 ).u, TILE_MAP( 0 ).v, masks[0].x, masks[0].y );
		++pVerts;
		pVerts->Setup( MAKE_COORD_X2, MAKE_COORD_Y2, 1, 1, MakeShade(heights[nMapY][nMapX1].shade), 
									 TILE_MAP( 1 ).u, TILE_MAP( 1 ).v, masks[1].x, masks[1].y );
		++pVerts;
		pVerts->Setup( MAKE_COORD_X3, MAKE_COORD_Y3, 1, 1, MakeShade(heights[nMapY1][nMapX].shade), 
									 TILE_MAP( 2 ).u, TILE_MAP( 2 ).v, masks[2].x, masks[2].y );
		++pVerts;
		pVerts->Setup( MAKE_COORD_X4, MAKE_COORD_Y4, 1, 1, MakeShade(heights[nMapY1][nMapX1].shade), 
									 TILE_MAP( 3 ).u, TILE_MAP( 3 ).v, masks[3].x, masks[3].y );
		++pVerts;
	}
	Reserve( pPatch->noiseverts, patch.noisecrosses.size()*4 );
	for ( STerrainPatchInfo::CCrossesList::const_iterator it = patch.noisecrosses.begin(); it != patch.noisecrosses.end(); ++it )
	{
		const int i = it->y, j = it->x;
		const int nMapY = patch.nStartY + i;
		const int nMapY1 = nMapY + 1;
		const int nMapX = patch.nStartX + j;
		const int nMapX1 = nMapX + 1;
		const float fPosY = ( fStartY + i ) * fTileSize;
		const float fPosX = ( fStartX + j ) * fTileSize;

		STerrainPatch::SVertex2 *pVerts = ResizeToAdd( pPatch->noiseverts, 4 );
		pVerts->Setup( MAKE_COORD_X1, MAKE_COORD_Y1, 1, 1, 0xffffffff, 0xff000000, MAKE_NOISE_X1, MAKE_NOISE_Y1 );
		++pVerts;
		pVerts->Setup( MAKE_COORD_X2, MAKE_COORD_Y2, 1, 1, 0xffffffff, 0xff000000, MAKE_NOISE_X2, MAKE_NOISE_Y2 );
		++pVerts;
		pVerts->Setup( MAKE_COORD_X3, MAKE_COORD_Y3, 1, 1, 0xffffffff, 0xff000000, MAKE_NOISE_X3, MAKE_NOISE_Y3 );
		++pVerts;
		pVerts->Setup( MAKE_COORD_X4, MAKE_COORD_Y4, 1, 1, 0xffffffff, 0xff000000, MAKE_NOISE_X4, MAKE_NOISE_Y4 );
		++pVerts;
	}
	pPatch->layercrossverts.clear();
	pPatch->layernoiseverts.clear();
	pPatch->layercrossverts.resize( patch.layercrosses.size() );
	pPatch->layernoiseverts.resize( patch.layercrosses.size() );
	for ( int nLayer = 0; nLayer != patch.layercrosses.size(); ++nLayer )
	{
		Reserve( pPatch->layercrossverts[nLayer], patch.layercrosses[nLayer].size()*4 );
		Reserve( pPatch->layernoiseverts[nLayer], patch.layercrosses[nLayer].size()*4 );
		for ( STerrainPatchInfo::CCrossesList::const_iterator it = patch.layercrosses[nLayer].begin(); it != patch.layercrosses[nLayer].end(); ++it )
		{
			const int i = it->y, j = it->x;
			const int nMapY = patch.nStartY + i;
			const int nMapY1 = nMapY + 1;
			const int nMapX = patch.nStartX + j;
			const int nMapX1 = nMapX + 1;
			const CVec2 *maps = tileset.tilemaps[it->tile].maps;
			const CVec2 *maskmaps = crosset.tilemaps[it->cross].maps;
			const float fPosY = ( fStartY + i ) * fTileSize;
			const float fPosX = ( fStartX + j ) * fTileSize;
			CVec2 masks[4];
			for ( int nCorner = 0; nCorner < 4; ++nCorner )
				masks[nCorner] = InsetMaskUV( maskmaps, nCorner, fInsU, fInsV );
			if ( it->flags & SCrossTileInfo::CROSS ) 
			{
				STerrainPatch::SVertex1 *pVerts = ResizeToAdd( pPatch->layercrossverts[nLayer], 4 );
				pVerts->Setup( MAKE_COORD_X1, MAKE_COORD_Y1, 1, 1, MakeShade(heights[nMapY][nMapX].shade), 
											 TILE_MAP( 0 ).u, TILE_MAP( 0 ).v, masks[0].x, masks[0].y );
				++pVerts;
				pVerts->Setup( MAKE_COORD_X2, MAKE_COORD_Y2, 1, 1, MakeShade(heights[nMapY][nMapX1].shade), 
											 TILE_MAP( 1 ).u, TILE_MAP( 1 ).v, masks[1].x, masks[1].y );
				++pVerts;
				pVerts->Setup( MAKE_COORD_X3, MAKE_COORD_Y3, 1, 1, MakeShade(heights[nMapY1][nMapX].shade), 
											 TILE_MAP( 2 ).u, TILE_MAP( 2 ).v, masks[2].x, masks[2].y );
				++pVerts;
				pVerts->Setup( MAKE_COORD_X4, MAKE_COORD_Y4, 1, 1, MakeShade(heights[nMapY1][nMapX1].shade), 
											 TILE_MAP( 3 ).u, TILE_MAP( 3 ).v, masks[3].x, masks[3].y );
				++pVerts;
			}
			if ( it->flags == SCrossTileInfo::MIXED )
			{
				const float fPosY = ( fStartY + i ) * fTileSize;
				const float fPosX = ( fStartX + j ) * fTileSize;
				CVec2 masks[4];
				for ( int nCorner = 0; nCorner < 4; ++nCorner )
					masks[nCorner] = InsetMaskUV( maskmaps, nCorner, fInsU, fInsV );

				STerrainPatch::SVertex1 *pVerts = ResizeToAdd( pPatch->layernoiseverts[nLayer], 4 );
				pVerts->Setup( MAKE_COORD_X1, MAKE_COORD_Y1, 1, 1, 0xffffffff, 
											 MAKE_NOISE_X1, MAKE_NOISE_Y1, masks[0].x, masks[0].y );
				++pVerts;
				pVerts->Setup( MAKE_COORD_X2, MAKE_COORD_Y2, 1, 1, 0xffffffff, 
											 MAKE_NOISE_X2, MAKE_NOISE_Y2, masks[1].x, masks[1].y );
				++pVerts;
				pVerts->Setup( MAKE_COORD_X3, MAKE_COORD_Y3, 1, 1, 0xffffffff, 
											 MAKE_NOISE_X3, MAKE_NOISE_Y3, masks[2].x, masks[2].y );
				++pVerts;
				pVerts->Setup( MAKE_COORD_X4, MAKE_COORD_Y4, 1, 1, 0xffffffff, 
											 MAKE_NOISE_X4, MAKE_NOISE_Y4, masks[3].x, masks[3].y );
				++pVerts;
			}
		}
	}
}
/*
void CreateWarFog( const float fX, const float fY, int nStartX, int nStartY, const std::unordered_map<DWORD, DWORD> &visibilities, 
									 const STerrainInfo &info, struct STerrainPatch *pPatch )
{
	const CArray2D<SVertexAltitude> &heights = info.altitudes;
	pPatch->warfogverts.resize( (STerrainPatchInfo::nSizeX + 1) * (STerrainPatchInfo::nSizeY + 1) );
	STerrainPatch::SVertex2 *pVerts = &( pPatch->warfogverts[0] );
	for ( int i=0; i<STerrainPatchInfo::nSizeY + 1; ++i )
	{
		const int nMapY = nStartY + i;
		for ( int j=0; j<STerrainPatchInfo::nSizeX + 1; ++j )
		{
			const int nMapX = nStartX + j;
			pVerts->Setup( MAKE_COORD_X1, MAKE_COORD_Y1, 1, 1, GetVisibilityColor(nMapX, nMapY, visibilities), 0xff000000, 0, 0 );
			++pVerts;
		}
	}
	pPatch->warfoginds.resize( STerrainPatchInfo::nSizeX * STerrainPatchInfo::nSizeY * 6 );
	WORD *pInds = &( pPatch->warfoginds[0] );
	for ( int i=0; i<STerrainPatchInfo::nSizeY; ++i )
	{
		for ( int j=0; j<STerrainPatchInfo::nSizeX; ++j )
		{
			const int nIdx0 = i*(STerrainPatchInfo::nSizeX + 1) + j;
			const int nIdx1 = nIdx0 + 1;
			const int nIdx2 = (i + 1) * (STerrainPatchInfo::nSizeX + 1) + j;
			const int nIdx3 = nIdx2 + 1;
			*pInds++ = nIdx0;
			*pInds++ = nIdx2;
			*pInds++ = nIdx1;

			*pInds++ = nIdx1;
			*pInds++ = nIdx2;
			*pInds++ = nIdx3;
		}
	}
}
*/
void CreateWarFog( const float fX, const float fY, int nStartX, int nStartY, const std::unordered_map<DWORD, DWORD> &visibilities, 
									 const STerrainInfo &info, struct STerrainPatch *pPatch )
{
	const CArray2D<SVertexAltitude> &heights = info.altitudes;
	const int nNumSubPatches = pPatch->bSubPatches[0] + pPatch->bSubPatches[1] + pPatch->bSubPatches[2] + pPatch->bSubPatches[3];
	const int nHalfSizeX = STerrainPatchInfo::nSizeX/2;
	const int nHalfSizeY = STerrainPatchInfo::nSizeY/2;
	const int nSizeX1 = nHalfSizeX + 1;
	const int nSizeY1 = nHalfSizeY + 1;
	pPatch->warfogverts.resize( nSizeX1 * nSizeY1 * nNumSubPatches );
	pPatch->warfoginds.resize( nHalfSizeX * nHalfSizeY * 6 * nNumSubPatches );
	int nFirstVertex = 0, nFirstIndex = 0;
	for ( int k = 0; k < 2; ++k )	// y
	{
		for ( int l = 0; l < 2; ++l )	// x
		{
			if ( pPatch->bSubPatches[(1 - k)*2 + l] == false ) 
				continue;
			STerrainPatch::SVertex2 *pVerts = &( pPatch->warfogverts[nFirstVertex] );
			for ( int i = nHalfSizeY*k; i < nHalfSizeY*(k + 1) + 1; ++i )
			{
				const int nMapY = nStartY + i;
				for ( int j = nHalfSizeX*l; j < nHalfSizeX*(l + 1) + 1; ++j )
				{
					const int nMapX = nStartX + j;
					pVerts->Setup( MAKE_COORD_X1, MAKE_COORD_Y1, 1, 1, GetVisibilityColor(nMapX, nMapY, visibilities), 0xff000000, 0, 0 );
					++pVerts;
				}
			}
			WORD *pInds = &( pPatch->warfoginds[nFirstIndex] );
			for ( int i = 0; i < nHalfSizeY; ++i )
			{
				for ( int j = 0; j < nHalfSizeX; ++j )
				{
					const int nIdx0 = nFirstVertex + i*nSizeX1 + j;
					const int nIdx1 = nIdx0 + 1;
					const int nIdx2 = nFirstVertex + (i + 1) * nSizeX1 + j;
					const int nIdx3 = nIdx2 + 1;
					*pInds++ = nIdx0;
					*pInds++ = nIdx2;
					*pInds++ = nIdx1;

					*pInds++ = nIdx1;
					*pInds++ = nIdx2;
					*pInds++ = nIdx3;
				}
			}
			nFirstVertex += nSizeX1 * nSizeY1;
			nFirstIndex += nHalfSizeX * nHalfSizeY * 6;
		}
	}
}
void CreateMarker( const float fX, const float fY, const std::vector< CTPoint<int> > &marker, const STerrainInfo &info,
									 IGFXVertices *pVertices, IGFXIndices *pIndices )
{
	const CArray2D<SVertexAltitude> &heights = info.altitudes;
	{
		CVerticesLock<SMarkerVertex> vertices( pVertices );
		SMarkerVertex *pVerts = vertices.GetBuffer();
		DWORD dwColor = 0x40ff0000, dwSpecular = 0xff000000;
		for ( int k=0; k<marker.size(); ++k )
		{
			const int i = marker[k].y;
			const int j = marker[k].x;
			
			const int nMapY = i;
			const int nMapY1 = nMapY + 1;
			const int nMapX = j;
			const int nMapX1 = nMapX + 1;

			pVerts->Setup( MAKE_COORD_X1, MAKE_COORD_Y1, 1, 1,
										 dwColor, dwSpecular, 0, 0 );
			++pVerts;
			pVerts->Setup( MAKE_COORD_X2, MAKE_COORD_Y2, 1, 1,
										 dwColor, dwSpecular, 0, 0 );
			++pVerts;
			pVerts->Setup( MAKE_COORD_X3, MAKE_COORD_Y3, 1, 1,
										 dwColor, dwSpecular, 0, 0 );
			++pVerts;
			pVerts->Setup( MAKE_COORD_X4, MAKE_COORD_Y4, 1, 1,
										 dwColor, dwSpecular, 0, 0 );
			++pVerts;
		}
	}
	{
		const int nNumMainTiles = marker.size();
		CIndicesLock<WORD> indices( pIndices );
		WORD *pInds = indices.GetBuffer();
		for ( int i=0, nIndex=0; i<nNumMainTiles; ++i, nIndex+=4 )
		{
			*pInds++ = nIndex + 0;
			*pInds++ = nIndex + 2;
			*pInds++ = nIndex + 1;
			*pInds++ = nIndex + 1;
			*pInds++ = nIndex + 2;
			*pInds++ = nIndex + 3;
		}
	}
}
inline const float GetHeight( int x, int y, const STerrainInfo &info )
{
	const CArray2D<SVertexAltitude> &heights = info.altitudes;
	const int nMapX = x/2;
	const int nMapY = y/2;
	if ( (nMapX < info.tiles.GetSizeX()) && (nMapY < info.tiles.GetSizeY()) && (nMapX >= 0) && (nMapY >= 0) ) 
	{
		if ( (x & 1) && (y & 1) ) 
			return ( heights[nMapY + 1][nMapX].fHeight + heights[nMapY][nMapX + 1].fHeight ) / 2.0f * fHeightCoeff;
		else if ( x & 1 )
			return ( heights[nMapY][nMapX + 1].fHeight + heights[nMapY + 1][nMapX + 1].fHeight ) / 2.0f * fHeightCoeff;
		else if ( y & 1 ) 
			return ( heights[nMapY + 1][nMapX].fHeight + heights[nMapY + 1][nMapX + 1].fHeight ) / 2.0f * fHeightCoeff;
		else
			return heights[nMapY][nMapX].fHeight * fHeightCoeff;
	}
	else
		return 0;
}
// An AI tile corner (column j + dj, row i + di, half a terrain tile each) on the
// screen: the 2003 offsets, or half the turned view's tile steps (groundTurn).
#define AI_MARK_X( dj, di ) ( groundTurn.bTurned ? fX + ( (j + (dj))*groundTurn.fColX + (i + (di))*groundTurn.fRowX ) / 2.0f : fX + ( j - i + (dj) - (di) ) * fCellSizeX / 2.0f )
#define AI_MARK_Y( dj, di ) ( groundTurn.bTurned ? fY + ( (j + (dj))*groundTurn.fColY + (i + (di))*groundTurn.fRowY ) / 2.0f : fY + ( j + i + (dj) + (di) ) * fCellSizeY / 2.0f )
void CreateAIMarker( const float fX, const float fY, const STerrainInfo &info, 
										 struct SAIPassabilityInfo *marker, int nMarkerSize, IGFXVertices *pVertices, IGFXIndices *pIndices )
{
	const CArray2D<SVertexAltitude> &heights = info.altitudes;
	{
		CVerticesLock<SMarkerVertex> vertices( pVertices );
		SMarkerVertex *pVerts = vertices.GetBuffer();
		const DWORD dwSpecular = 0xff000000;
		for ( int k = 0; k < nMarkerSize; ++k )
		{
			DWORD dwColor = marker[k].pass == 0 ? 0 : ( DWORD( 255UL - (GetMSB(DWORD(marker[k].pass)) + 1) * 32 ) << 8 ) | 0x80000000;
			
			const int i = info.AIY2Terra( int( marker[k].y ) );
			const int j = marker[k].x;
			pVerts->Setup( AI_MARK_X( 0, 0 ),  
										 AI_MARK_Y( 0, 0 ) - GetHeight( j, i, info ), 
										 1, 1, dwColor, dwSpecular, 0, 0 );
			++pVerts;
			pVerts->Setup( AI_MARK_X( 1, 0 ), 
										 AI_MARK_Y( 1, 0 ) - GetHeight( j + 1, i, info ), 
										 1, 1, dwColor, dwSpecular, 0, 0 );
			++pVerts;
			pVerts->Setup( AI_MARK_X( 0, 1 ), 
										 AI_MARK_Y( 0, 1 ) - GetHeight( j, i + 1, info ), 
										 1, 1, dwColor, dwSpecular, 0, 0 );
			++pVerts;
			pVerts->Setup( AI_MARK_X( 1, 1 ), 
										 AI_MARK_Y( 1, 1 ) - GetHeight( j + 1, i + 1, info ), 
										 1, 1, dwColor, dwSpecular, 0, 0 );
			++pVerts;
		}
	}
	{
		const int nNumMainTiles = nMarkerSize;
		CIndicesLock<WORD> indices( pIndices );
		WORD *pInds = indices.GetBuffer();
		for ( int i=0, nIndex=0; i<nNumMainTiles; ++i, nIndex+=4 )
		{
			*pInds++ = nIndex + 0;
			*pInds++ = nIndex + 2;
			*pInds++ = nIndex + 1;
			*pInds++ = nIndex + 1;
			*pInds++ = nIndex + 2;
			*pInds++ = nIndex + 3;
		}
	}
}
void CreateGrid( const STerrainPatch &patch, const STerrainInfo &info, 
								 std::vector<SGFXLineVertex> &vertices, std::vector<WORD> &indices )
{
	const CArray2D<SMainTileInfo> &tiles = info.tiles;
	const CArray2D<SVertexAltitude> &heights = info.altitudes;
	const DWORD dwColor = 0x80ffffff;
	vertices.resize( (STerrainPatchInfo::nSizeX + 1)*(STerrainPatchInfo::nSizeY + 1) );
	indices.resize( (STerrainPatchInfo::nSizeX + 1)*STerrainPatchInfo::nSizeY*2 + 
		              STerrainPatchInfo::nSizeX*(STerrainPatchInfo::nSizeY + 1)*2 );
	const float fLineSizeX = STerrainPatchInfo::nSizeX * fWorldCellSize;
	const float fLineSizeY = STerrainPatchInfo::nSizeY * fWorldCellSize;
	const float fX = patch.nX * fLineSizeX;
	const float fY = ( info.patches.GetSizeY() - patch.nY ) * fLineSizeY;
	SGFXLineVertex *pVertices = &( vertices[0] );
	for ( int i=0; i<STerrainPatchInfo::nSizeY + 1; ++i )
	{
		for ( int j=0; j<STerrainPatchInfo::nSizeX + 1; ++j )
		{
			pVertices->Setup( fX + j*fWorldCellSize, fY - i*fWorldCellSize, 
				                heights[patch.nY*STerrainPatchInfo::nSizeY + i][patch.nX*STerrainPatchInfo::nSizeX + j].fHeight, dwColor );
			++pVertices;
		}
	}
	WORD *pIndices = &( indices[0] );
	for ( int i = 0; i != STerrainPatchInfo::nSizeY + 1; ++i )
	{
		for ( int j = 0; j != STerrainPatchInfo::nSizeX; ++j )
		{
			*pIndices++ = i*(STerrainPatchInfo::nSizeY + 1) + j;
			*pIndices++ = i*(STerrainPatchInfo::nSizeY + 1) + j + 1;
		}
	}
	for ( int i = 0; i != STerrainPatchInfo::nSizeX + 1; ++i )
	{
		for ( int j = 0; j != STerrainPatchInfo::nSizeY; ++j )
		{
			*pIndices++ = j*(STerrainPatchInfo::nSizeX + 1) + i;
			*pIndices++ = (j + 1)*(STerrainPatchInfo::nSizeX + 1) + i;
		}
	}
}
