#include <vector>
//--------------------------------------------------------------------------------------
// AtgConsole.cpp
//
// Console class for simple applications that need no input and only console output.
// Use this INSTEAD of AtgApplication.
//
// Requires .TGA/.ABC files for the console font. 
//
// Xbox Advanced Technology Group.
// Copyright (C) Microsoft Corporation. All rights reserved.
//--------------------------------------------------------------------------------------
#include "stdafx.h"
#include <malloc.h>
#include "AtgConsole.h"
#include "AtgFont.h"
#include "AtgUtil.h"

// Ignore warning about "unused" pD3D variable
#pragma warning( disable: 4189 )

namespace ATG
{

//--------------------------------------------------------------------------------------
// Declarations
//--------------------------------------------------------------------------------------
// Global access to the main D3D device
extern D3DDevice* g_pd3dDevice;


//--------------------------------------------------------------------------------------
// Static variables
//--------------------------------------------------------------------------------------

// Private access to the main D3D device
D3DDevice* Console::m_pd3dDevice = NULL;


//--------------------------------------------------------------------------------------
// Structures
//--------------------------------------------------------------------------------------

// The device-creation presentation params with reasonable defaults
D3DPRESENT_PARAMETERS Console::m_d3dpp =
{
    640,                // BackBufferWidth;
    480,                // BackBufferHeight;
    D3DFMT_A8R8G8B8,    // BackBufferFormat;
    1,                  // BackBufferCount;
    D3DMULTISAMPLE_NONE,// MultiSampleType;
    0,                  // MultiSampleQuality;
    D3DSWAPEFFECT_DISCARD, // SwapEffect;
    NULL,               // hDeviceWindow;
    FALSE,              // Windowed;
    TRUE,               // EnableAutoDepthStencil;
    D3DFMT_D24S8,       // AutoDepthStencilFormat;
    0,                  // Flags;
    0,                  // FullScreen_RefreshRateInHz;
    D3DPRESENT_INTERVAL_IMMEDIATE, // FullScreen_PresentationInterval;
};


//--------------------------------------------------------------------------------------
// Name: Console()
// Desc: Initialize variables
//--------------------------------------------------------------------------------------
Console::Console()
{
    m_Buffer = NULL;
    m_Lines = NULL;
    m_bOutputToDebugChannel = FALSE;
	m_nScrollOffset = 0;
}


//--------------------------------------------------------------------------------------
// Name: ~Console()
// Desc: Destroy object
//--------------------------------------------------------------------------------------
Console::~Console()
{
    Destroy();
}


//--------------------------------------------------------------------------------------
// Name: Create()
// Desc: Initialize the class, create D3D and the font texture
//--------------------------------------------------------------------------------------
HRESULT Console::Create( LPCSTR strFontFileName, D3DCOLOR colBackColor,
                         D3DCOLOR colTextColor, UINT nLines )
{
    // Create Direct3D
    LPDIRECT3D9 pD3D = Direct3DCreate9( D3D_SDK_VERSION );

    m_d3dpp.BackBufferWidth = SCREEN_SIZE_X_720p;
    m_d3dpp.BackBufferHeight = SCREEN_SIZE_Y_720p;

    // Calculate the safe area
    UINT uiSafeAreaPct = SAFE_AREA_PCT_HDTV;

    m_cxSafeArea = ( m_d3dpp.BackBufferWidth * uiSafeAreaPct ) / 100;
    m_cySafeArea = ( m_d3dpp.BackBufferHeight * uiSafeAreaPct ) / 100;

    m_cxSafeAreaOffset = ( m_d3dpp.BackBufferWidth - m_cxSafeArea ) / 2;
    m_cySafeAreaOffset = ( m_d3dpp.BackBufferHeight - m_cySafeArea ) / 2;

    // Create the D3D device
    HRESULT hr = pD3D->CreateDevice( 0, D3DDEVTYPE_HAL, NULL,
                                     D3DCREATE_HARDWARE_VERTEXPROCESSING,
                                     &m_d3dpp, ( ::D3DDevice** )&m_pd3dDevice );
    if( FAILED( hr ) )
    {
        ATG_PrintError( "Could not create D3D device!\n" );
        DebugBreak();
    }

    // Allow global access to the device
    g_pd3dDevice = m_pd3dDevice;

    // Create the font
    hr = m_Font.Create( strFontFileName );
    if( FAILED( hr ) )
    {
        ATG_PrintError( "Could not create font.\n" );
        DebugBreak();
    }

    // Save the colors
    m_colBackColor = colBackColor;
    m_colTextColor = colTextColor;

    // Calculate the number of lines on the screen
    FLOAT fCharWidth, fCharHeight;
    m_Font.GetTextExtent( L"i", &fCharWidth, &fCharHeight, FALSE );

    m_cScreenHeight = ( UINT )( m_cySafeArea / fCharHeight );
    m_cScreenWidth = ( UINT )( m_cxSafeArea / fCharWidth );

    m_cScreenHeightVirtual = max( m_cScreenHeight, nLines );

    m_fLineHeight = fCharHeight;

    // Allocate memory to hold the lines
    m_Buffer = new WCHAR[ m_cScreenHeightVirtual * ( m_cScreenWidth + 1 ) ];
    m_Lines = new WCHAR*[ m_cScreenHeightVirtual ];

    // Set the line pointers as indexes into the buffer
    for( UINT i = 0; i < m_cScreenHeightVirtual; i++ )
    {
        m_Lines[ i ] = m_Buffer + ( m_cScreenWidth + 1 ) * i;
    }

    m_bSuspendFlag = FALSE;

    // Clear the screen
    Clear();

    return hr;
}


//--------------------------------------------------------------------------------------
// Name: Clear()
// Desc: Clear the screen
//--------------------------------------------------------------------------------------


VOID Console::ClearNoRender() { m_nCurLine = 0; m_cCurLineLength = 0; ZeroMemory( m_Buffer, m_cScreenHeightVirtual * ( m_cScreenWidth + 1 ) * sizeof( WCHAR ) ); }
VOID Console::Display( const CHAR* strText ) { while( strText && *strText ) Add( *strText++ ); Render(); }
VOID Console::Clear()
{
    m_nCurLine = 0;
    m_cCurLineLength = 0;
    ZeroMemory( m_Buffer, m_cScreenHeightVirtual * ( m_cScreenWidth + 1 ) * sizeof( WCHAR ) );

    Render();
}


//--------------------------------------------------------------------------------------
// Name: IncrementLine()
// Desc: Skip to the next line
//--------------------------------------------------------------------------------------
VOID Console::IncrementLine()
{
    m_nCurLine = ( m_nCurLine + 1 ) % m_cScreenHeightVirtual;
    m_cCurLineLength = 0;
    ZeroMemory( m_Lines[m_nCurLine], ( m_cScreenWidth + 1 ) * sizeof( WCHAR ) );
}


//--------------------------------------------------------------------------------------
// Name: ScrollUp()
// Desc: Scroll the text window upwards
//--------------------------------------------------------------------------------------
VOID Console::ScrollUp( INT nLines )
{
    // Scroll exactly one page height if requested
    if( nLines >= PAGE_UP )
    {
        nLines = ( INT )m_cScreenHeight;
    }
    else if( nLines <= PAGE_DOWN )
    {
        nLines = -( INT )m_cScreenHeight;
    }

    m_nScrollOffset += nLines;

    m_nScrollOffset %= m_cScreenHeightVirtual;
}


//--------------------------------------------------------------------------------------
// Name: Destroy()
// Desc: Tear everything down
//--------------------------------------------------------------------------------------
VOID Console::Destroy()
{
    // Delete the memory we've allocated
    if( m_Lines )
    {
        delete[] m_Lines;
        m_Lines = NULL;
    }

    if( m_Buffer )
    {
        delete[] m_Buffer;
        m_Buffer = NULL;
    }

    // Destroy the font
    m_Font.Destroy();

    if( m_pd3dDevice )
    {
        // Give GPU control back to the title
	    if( m_bSuspendFlag )
		    m_pd3dDevice->Resume();

        // Release the D3D resources
        m_pd3dDevice->Release();
    }

    m_pd3dDevice = NULL;
    g_pd3dDevice = NULL;

}


//--------------------------------------------------------------------------------------
// Name: Render()
// Desc: Render the console to the screen
//--------------------------------------------------------------------------------------
VOID Console::Render()
{
    // Give GPU control back to us
    if( m_bSuspendFlag )
        m_pd3dDevice->Resume();

    // Render the background
    RenderBackground( m_colBackColor, m_colBackColor );

    // The top line
    UINT nTextLine = ( m_nCurLine - m_cScreenHeight + m_cScreenHeightVirtual - m_nScrollOffset + 1 )
        % m_cScreenHeightVirtual;


    m_Font.Begin();

    for( UINT nScreenLine = 0; nScreenLine < m_cScreenHeight; nScreenLine++ )
    {
        FLOAT curX = ( FLOAT )( m_cxSafeAreaOffset );
        FLOAT curY = ( FLOAT )( m_cySafeAreaOffset + m_fLineHeight * nScreenLine );
        DWORD curCol = m_colTextColor;
        const WCHAR *p = m_Lines[nTextLine];
        while( p && *p )
        {
            if( (*p == 0x81 || *p == 0x82 || *p == 0x83 || *p == 0x84 || *p == 0x85 || *p == 0x8D || *p == 0x8F || *p == 0x90 || *p == 0x9D) )
            {
                if( *p == 0x81 ) curCol = 0xFF39FF14;      // Bright Xbox Green (A)
                else if( *p == 0x82 ) curCol = 0xFFFF6A00; // Vibrant Orange
                else if( *p == 0x83 ) curCol = 0xFF00F5FF; // Electric Cyan
                else if( *p == 0x84 ) curCol = 0xFFB84DFF; // Vivid Purple (START)
                else if( *p == 0x85 ) curCol = 0xFFFF4DA6; // Hot Pink (BACK)
                else if( *p == 0x8D ) curCol = 0xFFFF2424; // Bold Bright Red (B / Failure)
                else if( *p == 0x8F ) curCol = 0xFF2EA8FF; // Bright Xbox Blue (X / Success)
                else if( *p == 0x90 ) curCol = 0xFFFFB000; // Bright Amber-Yellow (Y / Warning)
                else curCol = m_colTextColor;                // White reset
                p++;
                continue;
            }
            std::vector<WCHAR> segV(256, 0); WCHAR *seg = &segV.front();
            int slen = 0;
            while( *p && !((*p == 0x81 || *p == 0x82 || *p == 0x83 || *p == 0x84 || *p == 0x85 || *p == 0x8D || *p == 0x8F || *p == 0x90 || *p == 0x9D)) && slen < 255 ) seg[slen++] = *p++;
            seg[slen] = 0;
            if( slen > 0 )
            {
                m_Font.DrawText( curX, curY, curCol, seg );
                FLOAT w = 0.0f, h = 0.0f;
                m_Font.GetTextExtent( seg, &w, &h );
                curX += w;
            }
        }

        nTextLine = ( nTextLine + 1 ) % m_cScreenHeightVirtual;
    }

    m_Font.End();

    // Present the scene
    m_pd3dDevice->Present( NULL, NULL, NULL, NULL );

    // Take away GPU control so that the Guide can be rendered
    m_bSuspendFlag = TRUE;
    m_pd3dDevice->Suspend();
}


//--------------------------------------------------------------------------------------
// Name: Add( CHAR )
// Desc: Convert ANSI to WCHAR and add to the current line
//--------------------------------------------------------------------------------------
VOID Console::Add( CHAR ch )
{
    WCHAR wch;

    INT ret = MultiByteToWideChar( CP_ACP,        // ANSI code page
                                   0,             // No flags
                                   &ch,           // Character to convert
                                   1,             // Convert one byte
                                   &wch,          // Target wide character buffer
                                   1 );           // One wide character

    assert( ret == 1 );

    Add( wch );
}



//--------------------------------------------------------------------------------------
// Name: Add( WCHAR )
// Desc: Add a wide character to the current line
//--------------------------------------------------------------------------------------
VOID Console::Add( WCHAR wch )
{
    // If this is a newline, just increment lines and move on
    if( wch == L'\n' )
    {
        IncrementLine();
        return;
    }

    BOOL bIncrementLine = FALSE;  // Whether to wrap to the next line

    if( m_cCurLineLength == m_cScreenWidth )
    {
        bIncrementLine = TRUE;
    }
    else
    {
        // Try to append the character to the line
        m_Lines[ m_nCurLine ][ m_cCurLineLength ] = wch;

        if( m_Font.GetTextWidth( m_Lines[ m_nCurLine ] ) > m_cxSafeArea )
        {
            // The line is too long, we need to wrap the character to the next line
            m_Lines[ m_nCurLine][ m_cCurLineLength ] = L'\0';
            bIncrementLine = TRUE;
        }
    }

    // If we need to skip to the next line, do so
    if( bIncrementLine )
    {
        IncrementLine();
        m_Lines[ m_nCurLine ][0] = wch;
    }

    m_cCurLineLength++;
}


//--------------------------------------------------------------------------------------
// Name: Format()
// Desc: Output a variable argument list using a format string
//--------------------------------------------------------------------------------------
VOID Console::Format( _In_z_ _Printf_format_string_ LPCSTR strFormat, ... )
{
    va_list pArgList;
    va_start( pArgList, strFormat );
    FormatV( strFormat, pArgList );
    va_end( pArgList );
}

VOID Console::Format( _In_z_ _Printf_format_string_ LPCWSTR wstrFormat, ... )
{
    va_list pArgList;
    va_start( pArgList, wstrFormat );
    FormatV( wstrFormat, pArgList );
    va_end( pArgList );
}


//--------------------------------------------------------------------------------------
// Name: FormatV()
// Desc: Output a va_list using a format string
//--------------------------------------------------------------------------------------
VOID Console::FormatV( _In_z_ _Printf_format_string_ LPCSTR strFormat, va_list pArgList )
{
    // Count the required length of the string
    DWORD dwStrLen = _vscprintf( strFormat, pArgList ) + 1;    // +1 = null terminator
    CHAR* strMessage = ( CHAR* )_malloca( dwStrLen );
    vsprintf_s( strMessage, dwStrLen, strFormat, pArgList );

    // Output the string to the console
	DWORD uStringLength = strlen( strMessage );
    for( DWORD i = 0; i < uStringLength; i++ )
    {
        Add( strMessage[i] );
    }

    // Output the string to the debug channel, if requested
    if( m_bOutputToDebugChannel )
    {
        OutputDebugStringA( strMessage );
    }

    // Render the new output
    Render();

    _freea( strMessage );
}

VOID Console::FormatV( _In_z_ _Printf_format_string_ LPCWSTR wstrFormat, va_list pArgList )
{
    // Count the required length of the string
    DWORD dwStrLen = _vscwprintf( wstrFormat, pArgList ) + 1;    // +1 = null terminator
    WCHAR* strMessage = ( WCHAR* )_malloca( dwStrLen * sizeof( WCHAR ) );
    vswprintf_s( strMessage, dwStrLen, wstrFormat, pArgList );

    // Output the string to the console
	DWORD uStringLength = wcslen( strMessage );
    for( DWORD i = 0; i < uStringLength; i++ )
    {
        Add( strMessage[i] );
    }

    // Output the string to the debug channel, if requested
    if( m_bOutputToDebugChannel )
    {
        OutputDebugStringW( strMessage );
    }

    // Render the new output
    Render();

    _freea( strMessage );

}

}
;  // namespace









namespace ATG {

VOID Console::GetFullScreenGridSize( UINT* outCols, UINT* outRows ) const
{
    if( outCols ) *outCols = 80;
    if( outRows ) *outRows = 28;
}

VOID Console::DisplayFullScreenLines( const CHAR* const* lines, UINT lineCount, UINT gridCols )
{
    if( m_bSuspendFlag )
        m_pd3dDevice->Resume();

    RenderBackground( m_colBackColor, m_colBackColor );
    m_Font.Begin();

    FLOAT cellW = ( gridCols > 0 ) ? ( ( FLOAT )m_d3dpp.BackBufferWidth / ( FLOAT )gridCols ) : 16.0f;
    FLOAT cellH = ( lineCount > 0 ) ? ( ( FLOAT )m_d3dpp.BackBufferHeight / ( FLOAT )lineCount ) : 25.7f;

    for( UINT r = 0; r < lineCount; ++r )
    {
        FLOAT curY = cellH * ( FLOAT )r;
        DWORD curCol = m_colTextColor;
        const unsigned char *p = ( const unsigned char* )lines[r];
        if( !p ) continue;

        // Lines prefixed with '\x01' are centered proportional text (e.g. Success Celebration banner)
        if( *p == 0x01 )
        {
            p++;
            // Measure visible text width to center horizontally across full 1280px width
            WCHAR plain[256];
            int plen = 0;
            for( const unsigned char *q = p; *q && plen < 255; ++q )
            {
                if( *q == 0x81 || *q == 0x82 || *q == 0x83 || *q == 0x84 || *q == 0x85 || *q == 0x8D || *q == 0x8F || *q == 0x90 || *q == 0x9D ) continue;
                plain[plen++] = ( WCHAR )(*q);
            }
            plain[plen] = 0;
            FLOAT totalW = 0.0f, totalH = 0.0f;
            if( plen > 0 ) m_Font.GetTextExtent( plain, &totalW, &totalH );
            FLOAT curX = ( ( FLOAT )m_d3dpp.BackBufferWidth - totalW ) * 0.5f;
            if( curX < 0.0f ) curX = 0.0f;
            while( *p )
            {
                if( *p == 0x81 || *p == 0x82 || *p == 0x83 || *p == 0x84 || *p == 0x85 || *p == 0x8D || *p == 0x8F || *p == 0x90 || *p == 0x9D )
                {
                    if( *p == 0x81 ) curCol = 0xFF39FF14;
                    else if( *p == 0x82 ) curCol = 0xFFFF6A00;
                    else if( *p == 0x83 ) curCol = 0xFF00F5FF;
                    else if( *p == 0x84 ) curCol = 0xFFB84DFF;
                    else if( *p == 0x85 ) curCol = 0xFFFF4DA6;
                    else if( *p == 0x8D ) curCol = 0xFFFF2424;
                    else if( *p == 0x8F ) curCol = 0xFF2EA8FF;
                    else if( *p == 0x90 ) curCol = 0xFFFFB000;
                    else curCol = m_colTextColor;
                    p++;
                    continue;
                }
                WCHAR seg[256];
                int slen = 0;
                while( *p && !(*p == 0x81 || *p == 0x82 || *p == 0x83 || *p == 0x84 || *p == 0x85 || *p == 0x8D || *p == 0x8F || *p == 0x90 || *p == 0x9D) && slen < 255 )
                    seg[slen++] = ( WCHAR )(*p++);
                seg[slen] = 0;
                if( slen > 0 )
                {
                    m_Font.DrawText( curX, curY, curCol, seg );
                    FLOAT w = 0.0f, h = 0.0f;
                    m_Font.GetTextExtent( seg, &w, &h );
                    curX += w;
                }
            }
            continue;
        }

        // Fixed-grid monospace cell placement: guarantees true 0..1280 x 0..720 edge-to-edge coverage
        UINT col = 0;
        while( *p )
        {
            if( *p == 0x81 || *p == 0x82 || *p == 0x83 || *p == 0x84 || *p == 0x85 || *p == 0x8D || *p == 0x8F || *p == 0x90 || *p == 0x9D )
            {
                if( *p == 0x81 ) curCol = 0xFF39FF14;
                else if( *p == 0x82 ) curCol = 0xFFFF6A00;
                else if( *p == 0x83 ) curCol = 0xFF00F5FF;
                else if( *p == 0x84 ) curCol = 0xFFB84DFF;
                else if( *p == 0x85 ) curCol = 0xFFFF4DA6;
                else if( *p == 0x8D ) curCol = 0xFFFF2424;
                else if( *p == 0x8F ) curCol = 0xFF2EA8FF;
                else if( *p == 0x90 ) curCol = 0xFFFFB000;
                else curCol = m_colTextColor;
                p++;
                continue;
            }
            unsigned char ch = *p++;
            if( ch != ' ' )
            {
                WCHAR gch[2] = { ( WCHAR )ch, 0 };
                m_Font.DrawText( cellW * ( FLOAT )col, curY, curCol, gch );
            }
            col++;
        }
    }

    m_Font.End();
    m_pd3dDevice->Present( NULL, NULL, NULL, NULL );
    if( m_bSuspendFlag )
        m_pd3dDevice->Suspend();
}

VOID Console::DisplayFullScreenColorGrid( const CHAR* chars, const D3DCOLOR* colors, UINT rows, UINT cols )
{
    if( !chars || !colors || rows == 0 || cols == 0 )
        return;

    if( m_bSuspendFlag )
        m_pd3dDevice->Resume();

    RenderBackground( m_colBackColor, m_colBackColor );
    m_Font.Begin();

    FLOAT cellW = ( FLOAT )m_d3dpp.BackBufferWidth / ( FLOAT )cols;
    FLOAT cellH = ( FLOAT )m_d3dpp.BackBufferHeight / ( FLOAT )rows;

    for( UINT r = 0; r < rows; ++r )
    {
        FLOAT curY = cellH * ( FLOAT )r;
        UINT rowOff = r * cols;
        for( UINT c = 0; c < cols; ++c )
        {
            unsigned char ch = ( unsigned char )chars[rowOff + c];
            D3DCOLOR col = colors[rowOff + c];
            if( ch > ' ' && ( col & 0x00FFFFFF ) != 0 )
            {
                WCHAR gch[2] = { ( WCHAR )ch, 0 };
                m_Font.DrawText( cellW * ( FLOAT )c, curY, col, gch );
            }
        }
    }

    m_Font.End();
    m_pd3dDevice->Present( NULL, NULL, NULL, NULL );
    if( m_bSuspendFlag )
        m_pd3dDevice->Suspend();
}

VOID Console::GetBackBufferSize( UINT* outW, UINT* outH ) const
{
    if( outW ) *outW = m_d3dpp.BackBufferWidth ? m_d3dpp.BackBufferWidth : 1280;
    if( outH ) *outH = m_d3dpp.BackBufferHeight ? m_d3dpp.BackBufferHeight : 720;
}

VOID Console::DisplayScreenGlyphs( const ScreenGlyph* glyphs, UINT count, INT renderMode )
{
    if( m_bSuspendFlag )
        m_pd3dDevice->Resume();

    RenderBackground( m_colBackColor, m_colBackColor );

    const LONG maxW = ( LONG )( m_d3dpp.BackBufferWidth ? m_d3dpp.BackBufferWidth : 1280 );
    const LONG maxH = ( LONG )( m_d3dpp.BackBufferHeight ? m_d3dpp.BackBufferHeight : 720 );

    // Pass 1: Hardware-accelerated 24-bit Pixel Art / CRT / Hybrid backdrop tiles
    if( renderMode == 1 || renderMode == 2 || renderMode == 3 )
    {
        for( UINT i = 0; i < count; ++i )
        {
            if( glyphs[i].isOverlay ) continue;
            unsigned char ch = ( unsigned char )glyphs[i].ch;
            D3DCOLOR col = glyphs[i].color;
            if( ch > ' ' && ( col & 0x00FFFFFF ) != 0 )
            {
                FLOAT sc = ( glyphs[i].scale > 0.1f ) ? glyphs[i].scale : 1.0f;
                FLOAT cellW = 15.0f * sc;
                FLOAT cellH = 26.0f * sc;
                FLOAT pad = ( renderMode == 2 ) ? 2.5f : 0.0f;

                D3DRECT rc;
                rc.x1 = ( LONG )glyphs[i].x;
                rc.y1 = ( LONG )glyphs[i].y;
                rc.x2 = ( LONG )( glyphs[i].x + cellW - pad + 0.5f );
                rc.y2 = ( LONG )( glyphs[i].y + cellH - pad + 0.5f );
                if( rc.x1 < 0 ) rc.x1 = 0;
                if( rc.y1 < 0 ) rc.y1 = 0;
                if( rc.x2 > maxW ) rc.x2 = maxW;
                if( rc.y2 > maxH ) rc.y2 = maxH;
                if( rc.x2 <= rc.x1 || rc.y2 <= rc.y1 ) continue;

                D3DCOLOR pixCol = col;
                if( renderMode == 3 )
                {
                    // Hybrid mode: dim backdrop pixel tile to 42% so bright ASCII pops cleanly on top
                    DWORD r = ( ( col >> 16 ) & 0xFF ) * 42 / 100;
                    DWORD g = ( ( col >> 8 ) & 0xFF ) * 42 / 100;
                    DWORD b = ( col & 0xFF ) * 42 / 100;
                    pixCol = 0xFF000000U | ( r << 16 ) | ( g << 8 ) | b;
                }
                m_pd3dDevice->Clear( 1, &rc, D3DCLEAR_TARGET, pixCol, 0.0f, 0 );
            }
        }
    }

    // Pass 2: ASCII text pass (all glyphs in ASCII/Hybrid mode; HUD overlays in Pixel Art modes)
    m_Font.Begin();
    for( UINT i = 0; i < count; ++i )
    {
        if( ( renderMode == 1 || renderMode == 2 ) && !glyphs[i].isOverlay ) continue;
        unsigned char ch = ( unsigned char )glyphs[i].ch;
        D3DCOLOR col = glyphs[i].color;
        if( ch > ' ' && ( col & 0x00FFFFFF ) != 0 )
        {
            FLOAT sc = ( glyphs[i].scale > 0.1f ) ? glyphs[i].scale : 1.0f;
            m_Font.SetScaleFactors( sc, sc );
            WCHAR gch[2] = { ( WCHAR )ch, 0 };
            m_Font.DrawText( glyphs[i].x, glyphs[i].y, col, gch );
        }
    }

    m_Font.SetScaleFactors( 1.0f, 1.0f );
    m_Font.End();
    m_pd3dDevice->Present( NULL, NULL, NULL, NULL );
    if( m_bSuspendFlag )
        m_pd3dDevice->Suspend();
}

} // namespace ATG
