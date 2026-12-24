#ifndef __FONT_FORMAT_H__
#define __FONT_FORMAT_H__
#pragma ONCE
struct SFontFormat
{
	struct SFontMetrics
	{
		int nHeight;												// native height of this font (in native pixels!)
		int nAscent;												// ascent (units above the base line) of characters (in native pixels!)
		int nDescent;												// descent (units below the base line) of characters (in native pixels!)
		int nInternalLeading;								// amount of leading (space) inside the bounds set by the dwHeight member
		int nExternalLeading;								// extra leading (space) that the application adds between rows
		int nAveCharWidth;									// average width of characters in the font (generally defined as the width of the letter x).
		int nMaxCharWidth;									// width of the widest character in the font
		float fSpaceWidth;									// width of the character ' ' (for the text formatting)
		BYTE cCharSet;											// character set of the font
		WORD wDefaultChar;									// value of the character to be substituted for characters not in the font
		int operator&( IStructureSaver &ss );
	};
	struct SCharDesc
	{
		float x1, y1, x2, y2;               // rect in texture's coords [0..1]
		float fA;                           // character's pre-space (A)
		float fB;														// character's width (B)
		float fC;														// character's post-space (C)
		float fWidth;                       // lone character's width (B + (C > 0 ? C : 0))
		int operator&( IStructureSaver &ss );
	};
	typedef std::unordered_map<WORD, SCharDesc> CCharacterMap;
	typedef std::unordered_map<DWORD, float> CKernMap;
	std::string szFaceName;								// face name of the font
	SFontMetrics metrics;									// font metrics
	CCharacterMap chars;									// all chars description
	CKernMap kerns;												// available kerning pairs
	int operator&( IStructureSaver &ss );
	SFontFormat& operator=( const SFontFormat &format )
	{
		szFaceName = format.szFaceName;
		memcpy( &metrics, &format.metrics, sizeof(metrics) );
		chars.clear();
		for ( CCharacterMap::const_iterator it = format.chars.begin(); it != format.chars.end(); ++it )
			memcpy( &(chars[it->first]), &(it->second), sizeof(it->second) );
		for ( CKernMap::const_iterator it = format.kerns.begin(); it != format.kerns.end(); ++it )
			kerns[it->first] = it->second;
		return *this;
	}
	const SCharDesc& GetChar( const WORD c ) const
	{
		// A nothing-glyph for the cases below: zero rect and advances, so the
		// character lays out as a zero-width space.
		static const SCharDesc emptyDesc = { };
		CCharacterMap::const_iterator pos = chars.find( c );
		if ( pos == chars.end() )
			pos = chars.find( metrics.wDefaultChar );
		if ( pos == chars.end() )
			pos = chars.find( WORD( '?' ) );
		if ( pos != chars.end() )
			return pos->second;
		// The character, the font's default and '?' are all absent: a glyph
		// this font lacks (text restored from a save made in another
		// language, for one). Draw the nothing-glyph instead of
		// dereferencing the map's end or substituting an arbitrary letter.
		if ( !chars.empty() )
		{
			NI_ASSERT_TF( false, NStr::Format( "GetChar: no character %d, no default %d, %d glyphs in the font (%d)", c, metrics.wDefaultChar, int( chars.size() ), metrics.nHeight ), return chars.begin()->second );
			return chars.begin()->second;
		}
		NI_ASSERT_TF( false, NStr::Format( "GetChar: the font (%d) has no glyphs", metrics.nHeight ), return emptyDesc );
		return emptyDesc;
	}
	float GetKern( WORD wLastChar, WORD wCurrChar ) const
	{
		CKernMap::const_iterator pos = kerns.find( (DWORD(wLastChar) << 16) | DWORD(wCurrChar) );
		return pos != kerns.end() ? pos->second : 0;
	}
	int GetHeight() const { return metrics.nHeight; }
  int GetLineSpace() const { return metrics.nHeight + metrics.nExternalLeading; }
  int GetAscent() const { return metrics.nAscent; }
  int GetDescent() const { return metrics.nDescent; }
};
#endif // __FONT_FORMAT_H__
