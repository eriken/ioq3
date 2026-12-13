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
/*
=======================================================================

ARENA MENU

Rocket Arena maps hold several arenas. The server lists them in
CS_ARENAS and each player's arena as "ar" in their CS_PLAYERS string;
picking one sends "arena <n>".

=======================================================================
*/

#include "ui_local.h"

#define ARENAS_FRAME		"menu/art/addbotframe"
#define MAX_ARENA_ROWS		16
#define ARENAS_PIC_SIZE		120
#define ARENAS_PIC_Y		110
#define ARENAS_ROWS_Y		240		// below the picture, inside the oval frame

typedef struct {
	menuframework_s	menu;
	menutext_s		rows[MAX_ARENA_ROWS];
	char			labels[MAX_ARENA_ROWS][48];
	qhandle_t		pics[MAX_ARENA_ROWS];
	int				numArenas;
} arenasmenu_t;

static arenasmenu_t	s_arenas;

/*
=================
UI_ArenaCount

Number of arenas on the current map, 0 when it isn't a Rocket Arena map.
=================
*/
int UI_ArenaCount( void ) {
	char	info[MAX_INFO_STRING];

	if ( !trap_GetConfigString( CS_ARENAS, info, sizeof( info ) ) ) {
		return 0;
	}
	return atoi( Info_ValueForKey( info, "n" ) );
}

static void Arenas_Event( void *ptr, int event ) {
	if ( event != QM_ACTIVATED ) {
		return;
	}
	trap_Cmd_ExecuteText( EXEC_APPEND, va( "arena %i\n", ((menucommon_s *)ptr)->id ) );
	UI_ForceMenuOff();
}

static void Arenas_Draw( void ) {
	int		cursor;

	UI_DrawHandlePic( 320 - 233, 240 - 166, 466, 332, trap_R_RegisterShaderNoMip( ARENAS_FRAME ) );
	UI_DrawProportionalString( 320, 84, "ARENAS", UI_CENTER, color_white );

	Menu_Draw( &s_arenas.menu );

	// picture of the arena under the cursor
	cursor = s_arenas.menu.cursor;
	if ( cursor >= 0 && cursor < s_arenas.numArenas && s_arenas.pics[cursor] ) {
		UI_DrawHandlePic( 320 - ARENAS_PIC_SIZE / 2, ARENAS_PIC_Y, ARENAS_PIC_SIZE, ARENAS_PIC_SIZE,
			s_arenas.pics[cursor] );
	}
}

/*
=================
UI_ArenaMenu
=================
*/
void UI_ArenaMenu( void ) {
	char			info[MAX_INFO_STRING];
	char			mapname[MAX_QPATH];
	uiClientState_t	cs;
	int				current;
	int				spacing;
	int				i;

	memset( &s_arenas, 0, sizeof( s_arenas ) );
	s_arenas.menu.wrapAround = qtrue;
	s_arenas.menu.fullscreen = qfalse;
	s_arenas.menu.draw = Arenas_Draw;

	trap_GetConfigString( CS_SERVERINFO, info, sizeof( info ) );
	Q_strncpyz( mapname, Info_ValueForKey( info, "mapname" ), sizeof( mapname ) );

	trap_GetClientState( &cs );
	trap_GetConfigString( CS_PLAYERS + cs.clientNum, info, sizeof( info ) );
	current = atoi( Info_ValueForKey( info, "ar" ) );

	trap_GetConfigString( CS_ARENAS, info, sizeof( info ) );
	s_arenas.numArenas = Com_Clamp( 0, MAX_ARENA_ROWS, atoi( Info_ValueForKey( info, "n" ) ) );
	spacing = s_arenas.numArenas > 5 ? 120 / s_arenas.numArenas : 24;

	for ( i = 0; i < s_arenas.numArenas; i++ ) {
		int		players = atoi( Info_ValueForKey( info, va( "p%i", i + 1 ) ) );
		menutext_s	*row = &s_arenas.rows[i];

		Com_sprintf( s_arenas.labels[i], sizeof( s_arenas.labels[i] ), "%s (%i)",
			Info_ValueForKey( info, va( "a%i", i + 1 ) ), players );
		s_arenas.pics[i] = trap_R_RegisterShaderNoMip( va( "arenashots/%s_%i", mapname, i + 1 ) );

		row->generic.type		= MTYPE_PTEXT;
		row->generic.flags		= QMF_CENTER_JUSTIFY|QMF_PULSEIFFOCUS;
		row->generic.x			= 320;
		row->generic.y			= ARENAS_ROWS_Y + i * spacing;
		row->generic.id			= i + 1;
		row->generic.callback	= Arenas_Event;
		row->string				= s_arenas.labels[i];
		row->color				= ( i + 1 == current ) ? color_white : color_red;
		row->style				= UI_CENTER|UI_SMALLFONT;
		Menu_AddItem( &s_arenas.menu, row );
	}

	UI_PushMenu( &s_arenas.menu );
	if ( current >= 1 && current <= s_arenas.numArenas ) {
		Menu_SetCursorToItem( &s_arenas.menu, &s_arenas.rows[current - 1] );
	}
}
