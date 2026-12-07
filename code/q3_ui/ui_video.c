/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Quake III Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
//
#include "ui_local.h"

void GraphicsOptions_MenuInit( void );

/*
=======================================================================

DRIVER INFORMATION MENU

=======================================================================
*/


#define DRIVERINFO_FRAMEL	"menu/art/frame2_l"
#define DRIVERINFO_FRAMER	"menu/art/frame1_r"
#define DRIVERINFO_BACK0	"menu/art/back_0"
#define DRIVERINFO_BACK1	"menu/art/back_1"

static char* driverinfo_artlist[] = 
{
	DRIVERINFO_FRAMEL,
	DRIVERINFO_FRAMER,
	DRIVERINFO_BACK0,
	DRIVERINFO_BACK1,
	NULL,
};

#define ID_DRIVERINFOBACK	100

typedef struct
{
	menuframework_s	menu;
	menutext_s		banner;
	menubitmap_s	back;
	menubitmap_s	framel;
	menubitmap_s	framer;
	char			presentMode[64];
} driverinfo_t;

static driverinfo_t	s_driverinfo;

/*
=================
DriverInfo_Event
=================
*/
static void DriverInfo_Event( void* ptr, int event )
{
	if (event != QM_ACTIVATED)
		return;

	switch (((menucommon_s*)ptr)->id)
	{
		case ID_DRIVERINFOBACK:
			UI_PopMenu();
			break;
	}
}

/*
=================
DriverInfo_MenuDraw
=================
*/
static void DriverInfo_MenuDraw( void )
{
	int	y;

	Menu_Draw( &s_driverinfo.menu );

	// the Vulkan extensions are listed in the console (vkinfo command)
	y = 144;
	UI_DrawString( 320, y, "GRAPHICS CARD", UI_CENTER|UI_SMALLFONT, color_red );
	y += SMALLCHAR_HEIGHT;
	UI_DrawString( 320, y, uis.glconfig.renderer_string, UI_CENTER|UI_SMALLFONT, text_color_normal );
	y += SMALLCHAR_HEIGHT;
	UI_DrawString( 320, y, uis.glconfig.vendor_string, UI_CENTER|UI_SMALLFONT, text_color_normal );

	y += 2 * SMALLCHAR_HEIGHT;
	UI_DrawString( 320, y, "DRIVER", UI_CENTER|UI_SMALLFONT, color_red );
	y += SMALLCHAR_HEIGHT;
	UI_DrawString( 320, y, uis.glconfig.version_string, UI_CENTER|UI_SMALLFONT, text_color_normal );

	y += 2 * SMALLCHAR_HEIGHT;
	UI_DrawString( 320, y, "DISPLAY", UI_CENTER|UI_SMALLFONT, color_red );
	y += SMALLCHAR_HEIGHT;
	UI_DrawString( 320, y, va( "%d x %d pixels, %s", uis.glconfig.vidWidth, uis.glconfig.vidHeight,
		uis.glconfig.isFullscreen ? "fullscreen" : "windowed" ), UI_CENTER|UI_SMALLFONT, text_color_normal );
	if ( uis.glconfig.displayFrequency ) {
		y += SMALLCHAR_HEIGHT;
		UI_DrawString( 320, y, va( "%d Hz", uis.glconfig.displayFrequency ), UI_CENTER|UI_SMALLFONT, text_color_normal );
	}

	if ( s_driverinfo.presentMode[0] ) {
		y += 2 * SMALLCHAR_HEIGHT;
		UI_DrawString( 320, y, "PRESENT MODE", UI_CENTER|UI_SMALLFONT, color_red );
		y += SMALLCHAR_HEIGHT;
		UI_DrawString( 320, y, s_driverinfo.presentMode, UI_CENTER|UI_SMALLFONT, text_color_normal );
	}
}

/*
=================
DriverInfo_Cache
=================
*/
void DriverInfo_Cache( void )
{
	int	i;

	// touch all our pics
	for (i=0; ;i++)
	{
		if (!driverinfo_artlist[i])
			break;
		trap_R_RegisterShaderNoMip(driverinfo_artlist[i]);
	}
}

/*
=================
UI_DriverInfo_Menu
=================
*/
static void UI_DriverInfo_Menu( void )
{
	// zero set all our globals
	memset( &s_driverinfo, 0 ,sizeof(driverinfo_t) );

	DriverInfo_Cache();

	s_driverinfo.menu.fullscreen = qtrue;
	s_driverinfo.menu.draw       = DriverInfo_MenuDraw;

	s_driverinfo.banner.generic.type  = MTYPE_BTEXT;
	s_driverinfo.banner.generic.x	  = 320;
	s_driverinfo.banner.generic.y	  = 16;
	s_driverinfo.banner.string		  = "DRIVER INFO";
	s_driverinfo.banner.color	      = color_white;
	s_driverinfo.banner.style	      = UI_CENTER;

	s_driverinfo.framel.generic.type  = MTYPE_BITMAP;
	s_driverinfo.framel.generic.name  = DRIVERINFO_FRAMEL;
	s_driverinfo.framel.generic.flags = QMF_INACTIVE;
	s_driverinfo.framel.generic.x	  = 0;
	s_driverinfo.framel.generic.y	  = 78;
	s_driverinfo.framel.width  	      = 256;
	s_driverinfo.framel.height  	  = 329;

	s_driverinfo.framer.generic.type  = MTYPE_BITMAP;
	s_driverinfo.framer.generic.name  = DRIVERINFO_FRAMER;
	s_driverinfo.framer.generic.flags = QMF_INACTIVE;
	s_driverinfo.framer.generic.x	  = 376;
	s_driverinfo.framer.generic.y	  = 76;
	s_driverinfo.framer.width  	      = 256;
	s_driverinfo.framer.height  	  = 334;

	s_driverinfo.back.generic.type	   = MTYPE_BITMAP;
	s_driverinfo.back.generic.name     = DRIVERINFO_BACK0;
	s_driverinfo.back.generic.flags    = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_driverinfo.back.generic.callback = DriverInfo_Event;
	s_driverinfo.back.generic.id	   = ID_DRIVERINFOBACK;
	s_driverinfo.back.generic.x		   = 0;
	s_driverinfo.back.generic.y		   = 480-64;
	s_driverinfo.back.width  		   = 128;
	s_driverinfo.back.height  		   = 64;
	s_driverinfo.back.focuspic         = DRIVERINFO_BACK1;

	trap_Cvar_VariableStringBuffer( "r_presentMode", s_driverinfo.presentMode, sizeof( s_driverinfo.presentMode ) );

	Menu_AddItem( &s_driverinfo.menu, &s_driverinfo.banner );
	Menu_AddItem( &s_driverinfo.menu, &s_driverinfo.framel );
	Menu_AddItem( &s_driverinfo.menu, &s_driverinfo.framer );
	Menu_AddItem( &s_driverinfo.menu, &s_driverinfo.back );

	UI_PushMenu( &s_driverinfo.menu );
}

/*
=======================================================================

GRAPHICS OPTIONS MENU

=======================================================================
*/

#define GRAPHICSOPTIONS_FRAMEL	"menu/art/frame2_l"
#define GRAPHICSOPTIONS_FRAMER	"menu/art/frame1_r"
#define GRAPHICSOPTIONS_BACK0	"menu/art/back_0"
#define GRAPHICSOPTIONS_BACK1	"menu/art/back_1"
#define GRAPHICSOPTIONS_ACCEPT0	"menu/art/accept_0"
#define GRAPHICSOPTIONS_ACCEPT1	"menu/art/accept_1"

#define ID_BACK2		101
#define ID_FULLSCREEN	102
#define ID_LIST			103
#define ID_MODE			104
#define ID_DRIVERINFO	105
#define ID_GRAPHICS		106
#define ID_SOUND		108
#define ID_RATIO		110
#define ID_VSYNC		111
#define ID_MAXFPS		112
#define ID_BRIGHTNESS	113

typedef struct {
	menuframework_s	menu;

	menutext_s		banner;
	menubitmap_s	framel;
	menubitmap_s	framer;

	menutext_s		graphics;
	menutext_s		sound;

	menulist_s		list;
	menulist_s		renderer;
	menulist_s		ratio;
	menulist_s		mode;
	menulist_s		tq;
	menulist_s  	fs;
	menulist_s  	vsync;
	menulist_s  	maxfps;
	menulist_s  	brightness;
	menulist_s  	lighting;
	menulist_s  	geometry;
	menulist_s  	aniso;
	menulist_s  	msaa;
	menutext_s		driverinfo;

	menubitmap_s	apply;
	menubitmap_s	back;
} graphicsoptions_t;

typedef struct
{
	int mode;
	qboolean fullscreen;
	int vsync;
	int tq;
	int lighting;
	int geometry;
	int aniso;
	int msaa;
} InitialVideoOptions_s;

static InitialVideoOptions_s	s_ivo;
static graphicsoptions_t		s_graphicsoptions;	

// vsync, anisotropic filtering and anti-aliasing are not part of the
// presets: picking one keeps their current settings
static InitialVideoOptions_s s_ivo_templates[] =
{
	{
		6, qtrue, 0, 3, 0, 2, 0
	},
	{
		4, qtrue, 0, 2, 0, 1, 0	// JDC: this was tq 3
	},
	{
		3, qtrue, 0, 2, 0, 1, 0
	},
	{
		2, qtrue, 0, 1, 0, 0, 0
	},
	{
		2, qtrue, 0, 1, 1, 0, 0
	},
	{
		3, qtrue, 0, 1, 0, 1, 0
	}
};

// Anisotropic Filtering choices: r_ext_max_anisotropy, with 0 meaning
// r_ext_texture_filter_anisotropic off. Textures are always trilinear.
static const int anisoValues[] = { 0, 2, 4, 8, 16 };
#define NUM_ANISO_VALUES ( ARRAY_LEN( anisoValues ) )

// Anti-aliasing choices: r_ext_multisample, the MSAA sample count
static const int msaaValues[] = { 0, 2, 4, 8 };
#define NUM_MSAA_VALUES ( ARRAY_LEN( msaaValues ) )

#define NUM_IVO_TEMPLATES ( ARRAY_LEN( s_ivo_templates ) )

// Max FPS choices for com_maxfps. The frame timer counts whole milliseconds,
// so only caps of 1000/n hold steady; these are the useful ones (166 and 333
// run at 166.7 and 333.3). 0 is unlimited.
static const int maxfpsValues[] = { 60, 85, 125, 166, 250, 333, 0 };
#define NUM_MAXFPS_VALUES ( ARRAY_LEN( maxfpsValues ) )

static const char *maxfpsNames[ NUM_MAXFPS_VALUES + 2 ] =
{
	"60",
	"85",
	"125",
	"166",
	"250",
	"333",
	"Unlimited",
	NULL,	// a value set in the console or config, if it is not listed
	NULL
};
static char maxfpsCustom[ 16 ];

// Brightness choices for r_gamma: 0.5 to 2.0 in tenths, as on the old
// Display menu slider (the renderer accepts up to 3.0, which washes out)
#define BRIGHTNESS_MIN		5	// in tenths
#define NUM_BRIGHTNESS		16

static const char *brightnessNames[ NUM_BRIGHTNESS + 2 ] =
{
	"0.5", "0.6", "0.7", "0.8", "0.9", "1.0", "1.1", "1.2",
	"1.3", "1.4", "1.5", "1.6", "1.7", "1.8", "1.9", "2.0",
	NULL,	// a value set in the console or config, if it is not listed
	NULL
};
static char brightnessCustom[ 16 ];

static const char *builtinResolutions[ ] =
{
	"320x240",
	"400x300",
	"512x384",
	"640x480",
	"800x600",
	"960x720",
	"1024x768",
	"1152x864",
	"1280x1024",
	"1600x1200",
	"2048x1536",
	"856x480",
	NULL
};

static const char *knownRatios[ ][2] =
{
	{ "1.25:1", "5:4"   },
	{ "1.33:1", "4:3"   },
	{ "1.50:1", "3:2"   },
	{ "1.56:1", "14:9"  },
	{ "1.60:1", "16:10" },
	{ "1.67:1", "5:3"   },
	{ "1.78:1", "16:9"  },
	{ NULL    , NULL    }
};

#define MAX_RESOLUTIONS	32

static const char* ratios[ MAX_RESOLUTIONS ];
static char ratioBuf[ MAX_RESOLUTIONS ][ 8 ];
static int ratioToRes[ MAX_RESOLUTIONS ];
static int resToRatio[ MAX_RESOLUTIONS ];

static char resbuf[ MAX_STRING_CHARS ];
static const char* detectedResolutions[ MAX_RESOLUTIONS ];
static char currentResolution[ 20 ];

static const char** resolutions = builtinResolutions;
static qboolean resolutionsDetected = qfalse;

/*
=================
GraphicsOptions_FindBuiltinResolution
=================
*/
static int GraphicsOptions_FindBuiltinResolution( int mode )
{
	int i;

	if( !resolutionsDetected )
		return mode;

	if( mode < 0 )
		return -1;

	for( i = 0; builtinResolutions[ i ]; i++ )
	{
		if( !Q_stricmp( builtinResolutions[ i ], detectedResolutions[ mode ] ) )
			return i;
	}

	return -1;
}

/*
=================
GraphicsOptions_FindDetectedResolution
=================
*/
static int GraphicsOptions_FindDetectedResolution( int mode )
{
	int i;

	if( !resolutionsDetected )
		return mode;

	if( mode < 0 || mode >= ARRAY_LEN( builtinResolutions ) - 1 )
		return -1;

	for( i = 0; detectedResolutions[ i ]; i++ )
	{
		if( !Q_stricmp( builtinResolutions[ mode ], detectedResolutions[ i ] ) )
			return i;
	}

	return -1;
}

/*
=================
GraphicsOptions_GetAspectRatios
=================
*/
static void GraphicsOptions_GetAspectRatios( void )
{
	int i, r;

	memset( ratioBuf, 0, sizeof( ratioBuf ) );

	// build ratio list from resolutions
	for( r = 0; resolutions[r]; r++ )
	{
		int w, h;
		char *x;
		char str[ sizeof(ratioBuf[0]) ];

		// calculate resolution's aspect ratio
		x = strchr( resolutions[r], 'x' ) + 1;
		Q_strncpyz( str, resolutions[r], x-resolutions[r] );
		w = atoi( str );
		h = atoi( x );
		// integer maths: the QVM's "%.2f" turns 1.78 into "2."
		w = h > 0 ? ( w * 100 + h / 2 ) / h : 0;
		Com_sprintf( str, sizeof(str), "%d.%02d:1", w / 100, w % 100 );

		// rename common ratios ("1.33:1" -> "4:3")
		for( i = 0; knownRatios[i][0]; i++ ) {
			if( !Q_stricmp( str, knownRatios[i][0] ) ) {
				Q_strncpyz( str, knownRatios[i][1], sizeof( str ) );
				break;
			}
		}

		// add ratio to list if it is new
		// establish res/ratio relationship
		for( i = 0; ratioBuf[i][0]; i++ )
		{
			if( !Q_stricmp( str, ratioBuf[i] ) )
				break;
		}
		if( !ratioBuf[i][0] )
		{
			Q_strncpyz( ratioBuf[i], str, sizeof(ratioBuf[i]) );
			ratioToRes[i] = r;
		}

		resToRatio[r] = i; 
	}

	// one entry per distinct ratio
	for( i = 0; ratioBuf[i][0]; i++ )
		ratios[i] = ratioBuf[i];
	ratios[i] = NULL;
}

/*
=================
GraphicsOptions_GetInitialVideo
=================
*/
static void GraphicsOptions_GetInitialVideo( void )
{
	s_ivo.mode        = s_graphicsoptions.mode.curvalue;
	s_ivo.fullscreen  = s_graphicsoptions.fs.curvalue;
	s_ivo.vsync       = s_graphicsoptions.vsync.curvalue;
	s_ivo.tq          = s_graphicsoptions.tq.curvalue;
	s_ivo.lighting    = s_graphicsoptions.lighting.curvalue;
	s_ivo.geometry    = s_graphicsoptions.geometry.curvalue;
	s_ivo.aniso       = s_graphicsoptions.aniso.curvalue;
	s_ivo.msaa        = s_graphicsoptions.msaa.curvalue;
}

/*
=================
GraphicsOptions_CurrentResolution

The window size r_mode asks for, in points; empty for the desktop size
=================
*/
static void GraphicsOptions_CurrentResolution( char *buf, int size )
{
	int mode = trap_Cvar_VariableValue( "r_mode" );

	if ( mode == -1 )
		Com_sprintf( buf, size, "%dx%d", (int)trap_Cvar_VariableValue( "r_customwidth" ),
			(int)trap_Cvar_VariableValue( "r_customheight" ) );
	else if ( mode >= 0 && mode < ARRAY_LEN( builtinResolutions ) - 1 )
		Q_strncpyz( buf, builtinResolutions[ mode ], size );
	else
		*buf = '\0';
}

/*
=================
GraphicsOptions_GetResolutions
=================
*/
static void GraphicsOptions_GetResolutions( void )
{
	trap_Cvar_VariableStringBuffer("r_availableModes", resbuf, sizeof(resbuf));
	if(*resbuf)
	{
		char* s = resbuf;
		unsigned int i = 0;
		while( s && i < ARRAY_LEN(detectedResolutions)-1 )
		{
			detectedResolutions[i++] = s;
			s = strchr(s, ' ');
			if( s )
				*s++ = '\0';
		}
		detectedResolutions[ i ] = NULL;

		// add the current window size if not in mode list; it's in points
		// like the list (glconfig.vidWidth is in pixels, twice as many on a
		// Retina display), and r_mode -2 is the desktop size, listed first
		GraphicsOptions_CurrentResolution( currentResolution, sizeof( currentResolution ) );
		if ( *currentResolution && i < ARRAY_LEN(detectedResolutions)-1 )
		{
			for( i = 0; detectedResolutions[ i ]; i++ )
			{
				if ( strcmp( detectedResolutions[ i ], currentResolution ) == 0 )
					break;
			}

			if ( detectedResolutions[ i ] == NULL )
			{
				detectedResolutions[ i++ ] = currentResolution;
				detectedResolutions[ i ] = NULL;
			}
		}

		resolutions = detectedResolutions;
		resolutionsDetected = qtrue;
	}
}

/*
=================
GraphicsOptions_CheckConfig
=================
*/
static void GraphicsOptions_CheckConfig( void )
{
	int i;

	for ( i = 0; i < NUM_IVO_TEMPLATES-1; i++ )
	{
		if ( GraphicsOptions_FindDetectedResolution(s_ivo_templates[i].mode) != s_graphicsoptions.mode.curvalue )
			continue;
		if ( s_ivo_templates[i].fullscreen != s_graphicsoptions.fs.curvalue )
			continue;
		if ( s_ivo_templates[i].tq != s_graphicsoptions.tq.curvalue )
			continue;
		if ( s_ivo_templates[i].lighting != s_graphicsoptions.lighting.curvalue )
			continue;
		if ( s_ivo_templates[i].geometry != s_graphicsoptions.geometry.curvalue )
			continue;
		s_graphicsoptions.list.curvalue = i;
		return;
	}

	// return 'Custom' ivo template
	s_graphicsoptions.list.curvalue = NUM_IVO_TEMPLATES - 1;
}

/*
=================
GraphicsOptions_UpdateMenuItems
=================
*/
static void GraphicsOptions_UpdateMenuItems( void )
{
	// fullscreen always uses the desktop size
	if ( s_graphicsoptions.fs.curvalue )
	{
		s_graphicsoptions.ratio.generic.flags |= QMF_GRAYED;
		s_graphicsoptions.mode.generic.flags |= QMF_GRAYED;
	}
	else
	{
		s_graphicsoptions.ratio.generic.flags &= ~QMF_GRAYED;
		s_graphicsoptions.mode.generic.flags &= ~QMF_GRAYED;
	}

	// with vsync on, the display's refresh rate sets the frame rate and
	// the engine ignores com_maxfps
	if ( s_graphicsoptions.vsync.curvalue )
		s_graphicsoptions.maxfps.generic.flags |= QMF_GRAYED;
	else
		s_graphicsoptions.maxfps.generic.flags &= ~QMF_GRAYED;

	s_graphicsoptions.apply.generic.flags |= QMF_HIDDEN|QMF_INACTIVE;

	if ( s_ivo.mode != s_graphicsoptions.mode.curvalue )
	{
		s_graphicsoptions.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}
	if ( s_ivo.fullscreen != s_graphicsoptions.fs.curvalue )
	{
		s_graphicsoptions.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}
	if ( s_ivo.vsync != s_graphicsoptions.vsync.curvalue )
	{
		s_graphicsoptions.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}
	if ( s_ivo.tq != s_graphicsoptions.tq.curvalue )
	{
		s_graphicsoptions.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}
	if ( s_ivo.lighting != s_graphicsoptions.lighting.curvalue )
	{
		s_graphicsoptions.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}
	if ( s_ivo.geometry != s_graphicsoptions.geometry.curvalue )
	{
		s_graphicsoptions.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}
	if ( s_ivo.aniso != s_graphicsoptions.aniso.curvalue )
	{
		s_graphicsoptions.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}
	if ( s_ivo.msaa != s_graphicsoptions.msaa.curvalue )
	{
		s_graphicsoptions.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}

	GraphicsOptions_CheckConfig();
}	

/*
=================
GraphicsOptions_ApplyChanges
=================
*/
static void GraphicsOptions_ApplyChanges( void *unused, int notification )
{
	if (notification != QM_ACTIVATED)
		return;

	trap_Cvar_SetValue( "r_picmip", 3 - s_graphicsoptions.tq.curvalue );

	if( resolutionsDetected )
	{
		// search for builtin mode that matches the detected mode
		int mode;
		if ( s_graphicsoptions.mode.curvalue == -1
			|| s_graphicsoptions.mode.curvalue >= ARRAY_LEN( detectedResolutions ) )
			s_graphicsoptions.mode.curvalue = 0;

		mode = GraphicsOptions_FindBuiltinResolution( s_graphicsoptions.mode.curvalue );
		if( mode == -1 )
		{
			char w[ 16 ], h[ 16 ];
			Q_strncpyz( w, detectedResolutions[ s_graphicsoptions.mode.curvalue ], sizeof( w ) );
			*strchr( w, 'x' ) = 0;
			Q_strncpyz( h,
					strchr( detectedResolutions[ s_graphicsoptions.mode.curvalue ], 'x' ) + 1, sizeof( h ) );
			trap_Cvar_Set( "r_customwidth", w );
			trap_Cvar_Set( "r_customheight", h );
		}

		trap_Cvar_SetValue( "r_mode", mode );
	}
	else
		trap_Cvar_SetValue( "r_mode", s_graphicsoptions.mode.curvalue );

	trap_Cvar_SetValue( "r_fullscreen", s_graphicsoptions.fs.curvalue );
	trap_Cvar_SetValue( "r_swapInterval", s_graphicsoptions.vsync.curvalue );
	trap_Cvar_SetValue( "r_vertexLight", s_graphicsoptions.lighting.curvalue );

	if ( s_graphicsoptions.geometry.curvalue == 3 )
	{
		trap_Cvar_SetValue( "r_lodBias", 0 );
		trap_Cvar_SetValue( "r_subdivisions", 2 );
	}
	else if ( s_graphicsoptions.geometry.curvalue == 2 )
	{
		trap_Cvar_SetValue( "r_lodBias", 0 );
		trap_Cvar_SetValue( "r_subdivisions", 4 );
	}
	else if ( s_graphicsoptions.geometry.curvalue == 1 )
	{
		trap_Cvar_SetValue( "r_lodBias", 1 );
		trap_Cvar_SetValue( "r_subdivisions", 12 );
	}
	else
	{
		trap_Cvar_SetValue( "r_lodBias", 1 );
		trap_Cvar_SetValue( "r_subdivisions", 20 );
	}

	if ( anisoValues[ s_graphicsoptions.aniso.curvalue ] )
	{
		trap_Cvar_SetValue( "r_ext_texture_filter_anisotropic", 1 );
		trap_Cvar_SetValue( "r_ext_max_anisotropy", anisoValues[ s_graphicsoptions.aniso.curvalue ] );
	}
	else
	{
		trap_Cvar_SetValue( "r_ext_texture_filter_anisotropic", 0 );
	}

	trap_Cvar_SetValue( "r_ext_multisample", msaaValues[ s_graphicsoptions.msaa.curvalue ] );

	trap_Cmd_ExecuteText( EXEC_APPEND, "vid_restart\n" );
}

/*
=================
GraphicsOptions_Event
=================
*/
static void GraphicsOptions_Event( void* ptr, int event ) {
	InitialVideoOptions_s *ivo;

	if( event != QM_ACTIVATED ) {
	 	return;
	}

	switch( ((menucommon_s*)ptr)->id ) {
	case ID_RATIO:
		s_graphicsoptions.mode.curvalue =
			ratioToRes[ s_graphicsoptions.ratio.curvalue ];
		// fall through to apply mode constraints
		
	case ID_MODE:
		s_graphicsoptions.ratio.curvalue =
			resToRatio[ s_graphicsoptions.mode.curvalue ];
		break;

	case ID_LIST:
		ivo = &s_ivo_templates[s_graphicsoptions.list.curvalue];

		s_graphicsoptions.mode.curvalue        = GraphicsOptions_FindDetectedResolution(ivo->mode);
		s_graphicsoptions.ratio.curvalue =
			resToRatio[ s_graphicsoptions.mode.curvalue ];
		s_graphicsoptions.tq.curvalue          = ivo->tq;
		s_graphicsoptions.lighting.curvalue    = ivo->lighting;
		s_graphicsoptions.geometry.curvalue    = ivo->geometry;
		s_graphicsoptions.fs.curvalue          = ivo->fullscreen;
		break;

	case ID_MAXFPS:
		// not latched, so it takes effect at once, without Apply
		if ( s_graphicsoptions.maxfps.curvalue < NUM_MAXFPS_VALUES )
			trap_Cvar_SetValue( "com_maxfps",
				maxfpsValues[ s_graphicsoptions.maxfps.curvalue ] );
		else
			trap_Cvar_Set( "com_maxfps", maxfpsCustom );
		break;

	case ID_BRIGHTNESS:
		// applied every frame by the renderer, so no Apply; the extra
		// entry is a value the menu leaves as it is
		if ( s_graphicsoptions.brightness.curvalue < NUM_BRIGHTNESS )
			trap_Cvar_SetValue( "r_gamma",
				( BRIGHTNESS_MIN + s_graphicsoptions.brightness.curvalue ) / 10.0f );
		break;

	case ID_DRIVERINFO:
		UI_DriverInfo_Menu();
		break;

	case ID_BACK2:
		UI_PopMenu();
		break;

	case ID_GRAPHICS:
		break;

	case ID_SOUND:
		UI_PopMenu();
		UI_SoundOptionsMenu();
		break;

	}
}


/*
================
GraphicsOptions_MenuDraw
================
*/
void GraphicsOptions_MenuDraw (void)
{
//APSFIX - rework this
	GraphicsOptions_UpdateMenuItems();

	Menu_Draw( &s_graphicsoptions.menu );
}

/*
=================
GraphicsOptions_SetMenuItems
=================
*/
static void GraphicsOptions_SetMenuItems( void )
{
	s_graphicsoptions.mode.curvalue =
		GraphicsOptions_FindDetectedResolution( trap_Cvar_VariableValue( "r_mode" ) );

	if ( s_graphicsoptions.mode.curvalue < 0 )
	{
		if( resolutionsDetected )
		{
			int i;
			char buf[sizeof(currentResolution)];

			// the desktop size (r_mode -2) is listed first
			s_graphicsoptions.mode.curvalue = 0;
			GraphicsOptions_CurrentResolution( buf, sizeof( buf ) );
			for(i = 0; *buf && detectedResolutions[i]; ++i)
			{
				if(!Q_stricmp(buf, detectedResolutions[i]))
				{
					s_graphicsoptions.mode.curvalue = i;
					break;
				}
			}
		}
		else
		{
			s_graphicsoptions.mode.curvalue = 3;
		}
	}
	s_graphicsoptions.ratio.curvalue =
		resToRatio[ s_graphicsoptions.mode.curvalue ];
	s_graphicsoptions.fs.curvalue = trap_Cvar_VariableValue("r_fullscreen");
	// the value Apply would keep, which may be waiting for a vid_restart
	s_graphicsoptions.vsync.curvalue = trap_Cvar_VariableValue( "r_swapInterval" ) != 0;
	s_graphicsoptions.tq.curvalue = 3-trap_Cvar_VariableValue( "r_picmip");
	if ( s_graphicsoptions.tq.curvalue < 0 )
	{
		s_graphicsoptions.tq.curvalue = 0;
	}
	else if ( s_graphicsoptions.tq.curvalue > 3 )
	{
		s_graphicsoptions.tq.curvalue = 3;
	}

	s_graphicsoptions.lighting.curvalue = trap_Cvar_VariableValue( "r_vertexLight" ) != 0;
	// the highest listed level not above r_ext_max_anisotropy
	s_graphicsoptions.aniso.curvalue = 0;
	if ( trap_Cvar_VariableValue( "r_ext_texture_filter_anisotropic" ) )
	{
		int i, max = trap_Cvar_VariableValue( "r_ext_max_anisotropy" );

		for ( i = 1; i < NUM_ANISO_VALUES && anisoValues[ i ] <= max; i++ )
			s_graphicsoptions.aniso.curvalue = i;
	}

	// the highest listed sample count not above r_ext_multisample
	{
		int i, samples = trap_Cvar_VariableValue( "r_ext_multisample" );

		s_graphicsoptions.msaa.curvalue = 0;
		for ( i = 1; i < NUM_MSAA_VALUES && msaaValues[ i ] <= samples; i++ )
			s_graphicsoptions.msaa.curvalue = i;
	}

	if ( trap_Cvar_VariableValue( "r_lodBias" ) > 0 )
	{
		if ( trap_Cvar_VariableValue( "r_subdivisions" ) >= 20 )
		{
			s_graphicsoptions.geometry.curvalue = 0;
		}
		else
		{
			s_graphicsoptions.geometry.curvalue = 1;
		}
	}
	else if ( trap_Cvar_VariableValue( "r_subdivisions" ) <= 2 )
	{
		s_graphicsoptions.geometry.curvalue = 3;
	}
	else
	{
		s_graphicsoptions.geometry.curvalue = 2;
	}
}

/*
=================
GraphicsOptions_InitMaxFPS

Selects com_maxfps in the list; a value that is not listed gets an entry
of its own. Must run before the control is added, which counts the names.
=================
*/
static void GraphicsOptions_InitMaxFPS( void )
{
	int i, value = trap_Cvar_VariableValue( "com_maxfps" );

	if ( value < 0 )
		value = 0;

	maxfpsNames[ NUM_MAXFPS_VALUES ] = NULL;
	for ( i = 0; i < NUM_MAXFPS_VALUES; i++ )
	{
		if ( maxfpsValues[ i ] == value )
		{
			s_graphicsoptions.maxfps.curvalue = i;
			return;
		}
	}

	Com_sprintf( maxfpsCustom, sizeof( maxfpsCustom ), "%d", value );
	maxfpsNames[ NUM_MAXFPS_VALUES ] = maxfpsCustom;
	s_graphicsoptions.maxfps.curvalue = NUM_MAXFPS_VALUES;
}

/*
=================
GraphicsOptions_InitBrightness

Selects r_gamma in the list; a value that is not a listed step gets an
entry of its own. Must run before the control is added.
=================
*/
static void GraphicsOptions_InitBrightness( void )
{
	float value = trap_Cvar_VariableValue( "r_gamma" ) * 10;
	int step = (int)( value + 0.5f );

	brightnessNames[ NUM_BRIGHTNESS ] = NULL;
	if ( step >= BRIGHTNESS_MIN && step < BRIGHTNESS_MIN + NUM_BRIGHTNESS
		&& value - step < 0.01f && step - value < 0.01f )
	{
		s_graphicsoptions.brightness.curvalue = step - BRIGHTNESS_MIN;
		return;
	}

	trap_Cvar_VariableStringBuffer( "r_gamma", brightnessCustom, sizeof( brightnessCustom ) );
	brightnessNames[ NUM_BRIGHTNESS ] = brightnessCustom;
	s_graphicsoptions.brightness.curvalue = NUM_BRIGHTNESS;
}

/*
================
GraphicsOptions_MenuInit
================
*/
void GraphicsOptions_MenuInit( void )
{
	static const char *s_graphics_options_names[] =
	{
		"Very High Quality",
		"High Quality",
		"Normal",
		"Fast",
		"Fastest",
		"Custom",
		NULL
	};

	static const char *lighting_names[] =
	{
		"Lightmap",
		"Vertex",
		NULL
	};

	static const char *aniso_names[] =
	{
		"Off",
		"2x",
		"4x",
		"8x",
		"16x",
		NULL
	};

	static const char *msaa_names[] =
	{
		"Off",
		"2x",
		"4x",
		"8x",
		NULL
	};
	// Texture Detail: index 3 - r_picmip; each step down halves the
	// texture resolution
	static const char *texture_names[] =
	{
		"Low",
		"Medium",
		"High",
		"Very High",
		NULL
	};
	static const char *quality_names[] =
	{
		"Low",
		"Medium",
		"High",
		"Very High",
		NULL
	};
	static const char *renderer_names[] =
	{
		"Vulkan",
		NULL
	};
	static const char *enabled_names[] =
	{
		"Off",
		"On",
		NULL
	};

	int y;

	// zero set all our globals
	memset( &s_graphicsoptions, 0 ,sizeof(graphicsoptions_t) );

	GraphicsOptions_GetResolutions();
	GraphicsOptions_GetAspectRatios();
	
	GraphicsOptions_Cache();

	s_graphicsoptions.menu.wrapAround = qtrue;
	s_graphicsoptions.menu.fullscreen = qtrue;
	s_graphicsoptions.menu.draw       = GraphicsOptions_MenuDraw;

	s_graphicsoptions.banner.generic.type  = MTYPE_BTEXT;
	s_graphicsoptions.banner.generic.x	   = 320;
	s_graphicsoptions.banner.generic.y	   = 16;
	s_graphicsoptions.banner.string  	   = "SYSTEM SETUP";
	s_graphicsoptions.banner.color         = color_white;
	s_graphicsoptions.banner.style         = UI_CENTER;

	s_graphicsoptions.framel.generic.type  = MTYPE_BITMAP;
	s_graphicsoptions.framel.generic.name  = GRAPHICSOPTIONS_FRAMEL;
	s_graphicsoptions.framel.generic.flags = QMF_INACTIVE;
	s_graphicsoptions.framel.generic.x	   = 0;
	s_graphicsoptions.framel.generic.y	   = 78;
	s_graphicsoptions.framel.width  	   = 256;
	s_graphicsoptions.framel.height  	   = 329;

	s_graphicsoptions.framer.generic.type  = MTYPE_BITMAP;
	s_graphicsoptions.framer.generic.name  = GRAPHICSOPTIONS_FRAMER;
	s_graphicsoptions.framer.generic.flags = QMF_INACTIVE;
	s_graphicsoptions.framer.generic.x	   = 376;
	s_graphicsoptions.framer.generic.y	   = 76;
	s_graphicsoptions.framer.width  	   = 256;
	s_graphicsoptions.framer.height  	   = 334;

	s_graphicsoptions.graphics.generic.type		= MTYPE_PTEXT;
	s_graphicsoptions.graphics.generic.flags	= QMF_RIGHT_JUSTIFY;
	s_graphicsoptions.graphics.generic.id		= ID_GRAPHICS;
	s_graphicsoptions.graphics.generic.callback	= GraphicsOptions_Event;
	s_graphicsoptions.graphics.generic.x		= 216;
	s_graphicsoptions.graphics.generic.y		= 240 - PROP_HEIGHT;
	s_graphicsoptions.graphics.string			= "GRAPHICS";
	s_graphicsoptions.graphics.style			= UI_RIGHT;
	s_graphicsoptions.graphics.color			= color_red;

	s_graphicsoptions.sound.generic.type		= MTYPE_PTEXT;
	s_graphicsoptions.sound.generic.flags		= QMF_RIGHT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_graphicsoptions.sound.generic.id			= ID_SOUND;
	s_graphicsoptions.sound.generic.callback	= GraphicsOptions_Event;
	s_graphicsoptions.sound.generic.x			= 216;
	s_graphicsoptions.sound.generic.y			= 240;
	s_graphicsoptions.sound.string				= "SOUND";
	s_graphicsoptions.sound.style				= UI_RIGHT;
	s_graphicsoptions.sound.color				= color_red;


	y = 240 - 7 * (BIGCHAR_HEIGHT + 2);
	s_graphicsoptions.list.generic.type     = MTYPE_SPINCONTROL;
	s_graphicsoptions.list.generic.name     = "Graphics Settings:";
	s_graphicsoptions.list.generic.flags    = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_graphicsoptions.list.generic.x        = 400;
	s_graphicsoptions.list.generic.y        = y;
	s_graphicsoptions.list.generic.callback = GraphicsOptions_Event;
	s_graphicsoptions.list.generic.id       = ID_LIST;
	s_graphicsoptions.list.itemnames        = s_graphics_options_names;
	y += 2 * ( BIGCHAR_HEIGHT + 2 );

	// read-only: Vulkan is the only renderer
	s_graphicsoptions.renderer.generic.type     = MTYPE_SPINCONTROL;
	s_graphicsoptions.renderer.generic.name     = "Graphics API:";
	s_graphicsoptions.renderer.generic.flags    = QMF_SMALLFONT|QMF_INACTIVE;
	s_graphicsoptions.renderer.generic.x        = 400;
	s_graphicsoptions.renderer.generic.y        = y;
	s_graphicsoptions.renderer.itemnames        = renderer_names;
	y += BIGCHAR_HEIGHT+2;

	s_graphicsoptions.ratio.generic.type     = MTYPE_SPINCONTROL;
	s_graphicsoptions.ratio.generic.name     = "Aspect Ratio:";
	s_graphicsoptions.ratio.generic.flags    = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_graphicsoptions.ratio.generic.x        = 400;
	s_graphicsoptions.ratio.generic.y        = y;
	s_graphicsoptions.ratio.itemnames        = ratios;
	s_graphicsoptions.ratio.generic.callback = GraphicsOptions_Event;
	s_graphicsoptions.ratio.generic.id       = ID_RATIO;
	y += BIGCHAR_HEIGHT+2;

	// references/modifies "r_mode"
	s_graphicsoptions.mode.generic.type     = MTYPE_SPINCONTROL;
	s_graphicsoptions.mode.generic.name     = "Resolution:";
	s_graphicsoptions.mode.generic.flags    = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_graphicsoptions.mode.generic.x        = 400;
	s_graphicsoptions.mode.generic.y        = y;
	s_graphicsoptions.mode.itemnames        = resolutions;
	s_graphicsoptions.mode.generic.callback = GraphicsOptions_Event;
	s_graphicsoptions.mode.generic.id       = ID_MODE;
	y += BIGCHAR_HEIGHT+2;

	// references/modifies "r_fullscreen"
	s_graphicsoptions.fs.generic.type     = MTYPE_SPINCONTROL;
	s_graphicsoptions.fs.generic.name	  = "Fullscreen:";
	s_graphicsoptions.fs.generic.flags	  = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_graphicsoptions.fs.generic.x	      = 400;
	s_graphicsoptions.fs.generic.y	      = y;
	s_graphicsoptions.fs.itemnames	      = enabled_names;
	y += BIGCHAR_HEIGHT+2;

	// references/modifies "r_swapInterval"
	s_graphicsoptions.vsync.generic.type     = MTYPE_SPINCONTROL;
	s_graphicsoptions.vsync.generic.name     = "V-Sync:";
	s_graphicsoptions.vsync.generic.flags    = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_graphicsoptions.vsync.generic.x        = 400;
	s_graphicsoptions.vsync.generic.y        = y;
	s_graphicsoptions.vsync.generic.id       = ID_VSYNC;
	s_graphicsoptions.vsync.itemnames        = enabled_names;
	y += BIGCHAR_HEIGHT+2;

	// references/modifies "com_maxfps"
	s_graphicsoptions.maxfps.generic.type     = MTYPE_SPINCONTROL;
	s_graphicsoptions.maxfps.generic.name     = "Max FPS:";
	s_graphicsoptions.maxfps.generic.flags    = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_graphicsoptions.maxfps.generic.x        = 400;
	s_graphicsoptions.maxfps.generic.y        = y;
	s_graphicsoptions.maxfps.generic.callback = GraphicsOptions_Event;
	s_graphicsoptions.maxfps.generic.id       = ID_MAXFPS;
	s_graphicsoptions.maxfps.itemnames        = maxfpsNames;
	GraphicsOptions_InitMaxFPS();
	y += BIGCHAR_HEIGHT+2;

	// references/modifies "r_gamma"
	s_graphicsoptions.brightness.generic.type     = MTYPE_SPINCONTROL;
	s_graphicsoptions.brightness.generic.name     = "Brightness:";
	s_graphicsoptions.brightness.generic.flags    = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_graphicsoptions.brightness.generic.x        = 400;
	s_graphicsoptions.brightness.generic.y        = y;
	s_graphicsoptions.brightness.generic.callback = GraphicsOptions_Event;
	s_graphicsoptions.brightness.generic.id       = ID_BRIGHTNESS;
	s_graphicsoptions.brightness.itemnames        = brightnessNames;
	GraphicsOptions_InitBrightness();
	y += BIGCHAR_HEIGHT+2;

	// references/modifies "r_vertexLight"
	s_graphicsoptions.lighting.generic.type  = MTYPE_SPINCONTROL;
	s_graphicsoptions.lighting.generic.name	 = "Lighting:";
	s_graphicsoptions.lighting.generic.flags = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_graphicsoptions.lighting.generic.x	 = 400;
	s_graphicsoptions.lighting.generic.y	 = y;
	s_graphicsoptions.lighting.itemnames     = lighting_names;
	y += BIGCHAR_HEIGHT+2;

	// references/modifies "r_lodBias" & "subdivisions"
	s_graphicsoptions.geometry.generic.type  = MTYPE_SPINCONTROL;
	s_graphicsoptions.geometry.generic.name	 = "Geometric Detail:";
	s_graphicsoptions.geometry.generic.flags = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_graphicsoptions.geometry.generic.x	 = 400;
	s_graphicsoptions.geometry.generic.y	 = y;
	s_graphicsoptions.geometry.itemnames     = quality_names;
	y += BIGCHAR_HEIGHT+2;

	// references/modifies "r_picmip"
	s_graphicsoptions.tq.generic.type	= MTYPE_SPINCONTROL;
	s_graphicsoptions.tq.generic.name	= "Texture Detail:";
	s_graphicsoptions.tq.generic.flags	= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_graphicsoptions.tq.generic.x		= 400;
	s_graphicsoptions.tq.generic.y		= y;
	s_graphicsoptions.tq.itemnames      = texture_names;
	y += BIGCHAR_HEIGHT+2;

	// references/modifies "r_ext_texture_filter_anisotropic" and
	// "r_ext_max_anisotropy"
	s_graphicsoptions.aniso.generic.type    = MTYPE_SPINCONTROL;
	s_graphicsoptions.aniso.generic.name    = "Anisotropic Filter:";
	s_graphicsoptions.aniso.generic.flags   = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_graphicsoptions.aniso.generic.x       = 400;
	s_graphicsoptions.aniso.generic.y       = y;
	s_graphicsoptions.aniso.itemnames       = aniso_names;
	y += BIGCHAR_HEIGHT+2;

	// references/modifies "r_ext_multisample"
	s_graphicsoptions.msaa.generic.type     = MTYPE_SPINCONTROL;
	s_graphicsoptions.msaa.generic.name     = "Anti-aliasing:";
	s_graphicsoptions.msaa.generic.flags    = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_graphicsoptions.msaa.generic.x        = 400;
	s_graphicsoptions.msaa.generic.y        = y;
	s_graphicsoptions.msaa.itemnames        = msaa_names;
	y += 2*BIGCHAR_HEIGHT;

	s_graphicsoptions.driverinfo.generic.type     = MTYPE_PTEXT;
	s_graphicsoptions.driverinfo.generic.flags    = QMF_CENTER_JUSTIFY|QMF_PULSEIFFOCUS;
	s_graphicsoptions.driverinfo.generic.callback = GraphicsOptions_Event;
	s_graphicsoptions.driverinfo.generic.id       = ID_DRIVERINFO;
	s_graphicsoptions.driverinfo.generic.x        = 320;
	s_graphicsoptions.driverinfo.generic.y        = y;
	s_graphicsoptions.driverinfo.string           = "Driver Info";
	s_graphicsoptions.driverinfo.style            = UI_CENTER|UI_SMALLFONT;
	s_graphicsoptions.driverinfo.color            = color_red;

	s_graphicsoptions.back.generic.type	    = MTYPE_BITMAP;
	s_graphicsoptions.back.generic.name     = GRAPHICSOPTIONS_BACK0;
	s_graphicsoptions.back.generic.flags    = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_graphicsoptions.back.generic.callback = GraphicsOptions_Event;
	s_graphicsoptions.back.generic.id	    = ID_BACK2;
	s_graphicsoptions.back.generic.x		= 0;
	s_graphicsoptions.back.generic.y		= 480-64;
	s_graphicsoptions.back.width  		    = 128;
	s_graphicsoptions.back.height  		    = 64;
	s_graphicsoptions.back.focuspic         = GRAPHICSOPTIONS_BACK1;

	s_graphicsoptions.apply.generic.type     = MTYPE_BITMAP;
	s_graphicsoptions.apply.generic.name     = GRAPHICSOPTIONS_ACCEPT0;
	s_graphicsoptions.apply.generic.flags    = QMF_RIGHT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_HIDDEN|QMF_INACTIVE;
	s_graphicsoptions.apply.generic.callback = GraphicsOptions_ApplyChanges;
	s_graphicsoptions.apply.generic.x        = 640;
	s_graphicsoptions.apply.generic.y        = 480-64;
	s_graphicsoptions.apply.width  		     = 128;
	s_graphicsoptions.apply.height  		 = 64;
	s_graphicsoptions.apply.focuspic         = GRAPHICSOPTIONS_ACCEPT1;

	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.banner );
	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.framel );
	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.framer );

	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.graphics );
	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.sound );

	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.list );
	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.renderer );
	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.ratio );
	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.mode );
	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.fs );
	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.vsync );
	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.maxfps );
	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.brightness );
	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.lighting );
	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.geometry );
	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.tq );
	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.aniso );
	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.msaa );
	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.driverinfo );

	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.back );
	Menu_AddItem( &s_graphicsoptions.menu, ( void * ) &s_graphicsoptions.apply );

	GraphicsOptions_SetMenuItems();
	GraphicsOptions_GetInitialVideo();
}


/*
=================
GraphicsOptions_Cache
=================
*/
void GraphicsOptions_Cache( void ) {
	trap_R_RegisterShaderNoMip( GRAPHICSOPTIONS_FRAMEL );
	trap_R_RegisterShaderNoMip( GRAPHICSOPTIONS_FRAMER );
	trap_R_RegisterShaderNoMip( GRAPHICSOPTIONS_BACK0 );
	trap_R_RegisterShaderNoMip( GRAPHICSOPTIONS_BACK1 );
	trap_R_RegisterShaderNoMip( GRAPHICSOPTIONS_ACCEPT0 );
	trap_R_RegisterShaderNoMip( GRAPHICSOPTIONS_ACCEPT1 );
}


/*
=================
UI_GraphicsOptionsMenu
=================
*/
void UI_GraphicsOptionsMenu( void ) {
	GraphicsOptions_MenuInit();
	UI_PushMenu( &s_graphicsoptions.menu );
	Menu_SetCursorToItem( &s_graphicsoptions.menu, &s_graphicsoptions.graphics );
}

