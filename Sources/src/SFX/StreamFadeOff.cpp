#include "StdAfx.h"
#include "StreamFadeOff.h"

int CStreamFadeOff::operator&( IStructureSaver &ss )
{
	CSaverAccessor saver = &ss;
	// A fade running while the game is saved must not race the restore
	// that resets its flags below: stop the worker before any field
	// moves.
	if ( saver.IsReading() )
		Clear();
	saver.Add( 1, &fVolume );
	saver.Add( 3, &fVolumeSpeed );
	if ( saver.IsReading() )
	{
		InitConsts();
		bool bRun = true;
		saver.Add( 4, &bRun );
		// A save written with the sound off stores a zero speed; resuming
		// would divide by it, and a huge quotient would not fit an int.
		// Skip the resume unless the saved fade is representable.
		if ( bRun && fVolumeSpeed > 0.0f && fVolume > 0.0f )
		{
			const float fTime = fVolume / fVolumeSpeed;
			if ( fTime > 0.0f && fTime < 1.0e9f )
				Fade( int( fTime ) );
		}
	}
	else if ( IsFading() )
	{
		bool bRun = true;
		saver.Add( 4, &bRun );
	}
	return 0;
}

void CStreamFadeOff::InitConsts()
{
	pSFX = GetSingleton<ISFX>();
	bStopping = false;
	bThreadStarted = false;
	bWorkerFinished = false;
	nFinishedPending.store( 0 );
}

CStreamFadeOff::~CStreamFadeOff() { Clear(); }

bool CStreamFadeOff::Segment( const int nTimeDelta )
{
	if ( !pSFX ) return false;
	const float fDVolume = ( timeAccumulator + nTimeDelta ) * fVolumeSpeed;
	if ( fVolume != 0.0f && fDVolume > 0.01 )
	{
		fVolume = Max( 0.0f, fVolume - fDVolume );
		pSFX->SetStreamVolume( fVolume );
		timeAccumulator = 0;
	}
	else timeAccumulator += nTimeDelta;
	return fVolume > 0 || timeAccumulator < 500;
}

void CStreamFadeOff::Step()
{
	if ( !Segment( 100 ) )
	{
		bWorkerFinished = true;
		nFinishedPending.store( 1 );
		FinishThread();
	}
}

void CStreamFadeOff::Clear()
{
	if ( bStopping ) return;
	bStopping = true;
	if ( bThreadStarted ) StopThread();
	bThreadStarted = false;
	bWorkerFinished = false;
	bStopping = false;
}

void CStreamFadeOff::Fade( const unsigned int nTimeToFade )
{
	// A zero fade time (no sound device: the stream is off, there is nothing
	// to fade) would divide by zero below - skip the fade entirely.
	if ( !pSFX || nTimeToFade == 0 )
		return;
	Clear();
	fVolume = pSFX->GetStreamVolume();
	fVolumeSpeed = fVolume / nTimeToFade;
	timeAccumulator = 0;
	bWorkerFinished = false;
	bThreadStarted = true;
	RunThread();
}

bool CStreamFadeOff::IsFading() const
{
	return bThreadStarted && !bWorkerFinished;
}
