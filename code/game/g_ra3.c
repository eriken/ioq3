/*
===========================================================================
Rocket Arena style play on RA3 maps.

RA3 maps tag every spawn point and intermission camera with an "arena"
number, and worldspawn's "arena" key says how many arenas the map has. Each
arena runs on its own: players queue in it as spectators, two sides from
the front of the queue fight with a full loadout, the winning side stays and
the losers go to the back of the queue.

Each arena is made for one to four players a side, by its size (see
TeamSizeForSpawns). Skirmish adds bots for that many, and arenas made for
one a side stay one-on-one.

Arenas made for two or more a side have fixed teams: every player there is
red or blue (Skirmish's choice, "\team red|blue", or the smaller team), the
rounds are always red against blue, and each team's round wins are kept.
Everyone on a team fights: sides grow past the arena's own size as players
join (see MaxPerSide). Only players the other team can't match, or the
arena has no room for, wait in their team's queue.

In the base game, "\arena" lists arenas and "\arena <n>" joins one. It
also answers RA3's own menu commands (see docs/ra3-protocol.md in
ioq3-rocket-arena): "arenas" sends the arena list, "moveto <row>" joins.
===========================================================================
*/

#include "g_local.h"

#define RA3_MAX_ARENAS		16
#define RA3_COUNTDOWN_MS	3000
#define RA3_ROUNDOVER_MS	2500
#define RA3_MAX_TEAM		8

// arenaQueueShown values besides a place in the queue (0 = next)
#define RA3_QUEUE_UNSENT	-3
#define RA3_QUEUE_NONE		-2	// fighting, or not in an arena
#define RA3_QUEUE_SITOUT	-1

// arena game types, as RA3's arena list names them
#define RA3_GT_ROCKETARENA	0

typedef enum {
	AS_IDLE,		// nobody fighting
	AS_PRACTICE,	// one player alone, free to roam
	AS_COUNTDOWN,	// two fighters spawned, no damage yet
	AS_FIGHT,
	AS_ROUNDOVER	// someone died; short pause before the next round
} arenaState_t;

typedef struct {
	char			name[64];
	gentity_t		*spot;			// intermission camera for spectators
	int				numSpawns;

	arenaState_t	state;
	int				stateTime;		// when the countdown or pause ends
	int				lastCount;		// last countdown second announced
	int				teamSize;		// players per side the arena is made for
	int				perSide;		// players per side this round
	int				fighters[2][RA3_MAX_TEAM];	// client numbers, -1 for none
	int				winner;			// side that won the last round, -1 for a draw

	// the side that won stays on for the next round
	int				champs[RA3_MAX_TEAM];
	int				numChamps;

	// team skins: the winners keep their colour, challengers get the other
	int				champColor;		// 0 red, 1 blue
	int				sideColor[2];

	// team arenas: side 0 is always red, side 1 blue
	qboolean		teams;
	int				score[2];		// rounds won by red and blue
	int				lastJoin;		// when someone last joined the arena or a team
} arena_t;

static const char *teamNames[2] = { S_COLOR_RED "Red" S_COLOR_WHITE, S_COLOR_BLUE "Blue" S_COLOR_WHITE };

static arena_t	arenas[RA3_MAX_ARENAS + 1];	// 1-based, 0 is the lobby
static int		numArenas;

/*
================
RA3_SetArenaCount

Called from SP_worldspawn with the map's "arena" key, before the other
entities spawn.
================
*/
void RA3_SetArenaCount( int count ) {
	if ( count > RA3_MAX_ARENAS ) {
		G_Printf( "RA3: map has %i arenas, using the first %i\n", count, RA3_MAX_ARENAS );
		count = RA3_MAX_ARENAS;
	}
	numArenas = count > 0 ? count : 0;
}

qboolean RA3_Active( void ) {
	return numArenas > 0;
}

static qboolean FighterOut( int a, int n );

/*
================
TeamSizeForSpawns

Players per side for an arena, from how many spawn points it has: a rough
measure of its size. Keep in step with team_size() in
misc/rocket-arena/install-maps.py, which tells Skirmish how many bots to add.
================
*/
static int TeamSizeForSpawns( int spawns ) {
	if ( spawns >= 30 ) {
		return 4;
	}
	if ( spawns >= 16 ) {
		return 3;
	}
	if ( spawns >= 8 ) {
		return 2;
	}
	return 1;
}

/*
================
MaxPerSide

The most players a side can have. Team arenas take as many as join, as long
as every fighter has a spawn point to itself.
================
*/
static int MaxPerSide( int a ) {
	int max = arenas[a].teamSize;

	if ( arenas[a].teams && arenas[a].numSpawns / 2 > max ) {
		max = arenas[a].numSpawns / 2;
	}
	return max < RA3_MAX_TEAM ? max : RA3_MAX_TEAM;
}

static void ClearFighters( int a ) {
	int s, i;

	for ( s = 0; s < 2; s++ ) {
		for ( i = 0; i < RA3_MAX_TEAM; i++ ) {
			arenas[a].fighters[s][i] = -1;
		}
	}
	arenas[a].perSide = 0;
}

static int ClientArena( gentity_t *ent ) {
	return ent->client ? ent->client->pers.arena : 0;
}

/*
================
RA3_Init

Called after the map's entities have spawned.
================
*/
void RA3_Init( void ) {
	gentity_t	*ent;
	int			a;

	memset( arenas, 0, sizeof( arenas ) );
	if ( !RA3_Active() ) {
		return;
	}

	for ( a = 1; a <= numArenas; a++ ) {
		Com_sprintf( arenas[a].name, sizeof( arenas[a].name ), "Arena %i", a );
		ClearFighters( a );
		arenas[a].winner = -1;
	}

	ent = NULL;
	while ( ( ent = G_Find( ent, FOFS( classname ), "info_player_intermission" ) ) != NULL ) {
		if ( ent->arena < 1 || ent->arena > numArenas ) {
			continue;
		}
		arenas[ent->arena].spot = ent;
		if ( ent->message && ent->message[0] ) {
			Q_strncpyz( arenas[ent->arena].name, ent->message, sizeof( arenas[ent->arena].name ) );
		}
	}

	ent = NULL;
	while ( ( ent = G_Find( ent, FOFS( classname ), "info_player_deathmatch" ) ) != NULL ) {
		if ( ent->arena >= 1 && ent->arena <= numArenas ) {
			arenas[ent->arena].numSpawns++;
		}
	}

	for ( a = 1; a <= numArenas; a++ ) {
		arenas[a].teamSize = TeamSizeForSpawns( arenas[a].numSpawns );
		arenas[a].teams = arenas[a].teamSize >= 2;
		G_Printf( "RA3 arena %i: %s, %i spawns, %iv%i%s%s\n", a, arenas[a].name,
			arenas[a].numSpawns, arenas[a].teamSize, arenas[a].teamSize,
			arenas[a].teams ? " teams" : "", arenas[a].spot ? "" : ", no camera" );
	}
}

/*
================
Clients in arenas
================
*/
static qboolean ClientInArena( int clientNum, int a ) {
	gclient_t *cl;

	if ( clientNum < 0 || clientNum >= level.maxclients ) {
		return qfalse;
	}
	cl = &level.clients[clientNum];
	return cl->pers.connected == CON_CONNECTED && cl->pers.arena == a;
}

static int ArenaPlayerCount( int a ) {
	int i, count = 0;

	for ( i = 0; i < level.maxclients; i++ ) {
		if ( ClientInArena( i, a ) ) {
			count++;
		}
	}
	return count;
}

// Players in the arena who take turns: everyone but those sitting out.
static int QueueCount( int a ) {
	int i, count = 0;

	for ( i = 0; i < level.maxclients; i++ ) {
		if ( ClientInArena( i, a ) && !level.clients[i].pers.arenaSitOut ) {
			count++;
		}
	}
	return count;
}

// Which side a client fights on this round, or -1.
static int FighterSide( int a, int clientNum ) {
	int s, i;

	if ( a < 1 || a > numArenas || clientNum < 0 ) {
		return -1;
	}
	for ( s = 0; s < 2; s++ ) {
		for ( i = 0; i < arenas[a].perSide; i++ ) {
			if ( arenas[a].fighters[s][i] == clientNum ) {
				return s;
			}
		}
	}
	return -1;
}

// A client's team in team arenas: 0 red, 1 blue, -1 none.
static int TeamSide( int clientNum ) {
	team_t t = level.clients[clientNum].sess.arenaTeam;

	return t == TEAM_RED ? 0 : t == TEAM_BLUE ? 1 : -1;
}

/*
================
RA3_ArenaTeam

0 outside team arenas, else 1 red or 2 blue.
================
*/
int RA3_ArenaTeam( int clientNum ) {
	int a;

	if ( !RA3_Active() || clientNum < 0 || clientNum >= level.maxclients ) {
		return 0;
	}
	a = level.clients[clientNum].pers.arena;
	if ( a < 1 || a > numArenas || !arenas[a].teams ) {
		return 0;
	}
	return TeamSide( clientNum ) + 1;
}

// Players on a team in the arena, leaving out one client; queued leaves
// out those sitting out too.
static int ArenaTeamCount( int a, int side, int skip, qboolean queued ) {
	int i, count = 0;

	for ( i = 0; i < level.maxclients; i++ ) {
		if ( i == skip || !ClientInArena( i, a ) || TeamSide( i ) != side
			|| ( queued && level.clients[i].pers.arenaSitOut ) ) {
			continue;
		}
		count++;
	}
	return count;
}

// The client in the arena who has been in the queue longest, leaving out
// those already picked; only from one team's queue if side >= 0.
static int NextInQueue( int a, const qboolean *picked, int side ) {
	int i, best = -1;

	for ( i = 0; i < level.maxclients; i++ ) {
		if ( ( picked && picked[i] ) || !ClientInArena( i, a ) || level.clients[i].pers.arenaSitOut
			|| ( side >= 0 && TeamSide( i ) != side ) ) {
			continue;
		}
		if ( best < 0 || level.clients[i].pers.arenaQueueTime < level.clients[best].pers.arenaQueueTime ) {
			best = i;
		}
	}
	return best;
}

static void ArenaPrint( int a, const char *cmd ) {
	int i;

	for ( i = 0; i < level.maxclients; i++ ) {
		if ( ClientInArena( i, a ) ) {
			trap_SendServerCommand( i, cmd );
		}
	}
}

/*
================
Putting clients into the world
================
*/
static void PlaceClient( gentity_t *ent, team_t team ) {
	gclient_t *cl = ent->client;

	if ( ent->r.linked ) {
		trap_UnlinkEntity( ent );
	}
	cl->sess.sessionTeam = team;
	cl->sess.spectatorState = team == TEAM_SPECTATOR ? SPECTATOR_FREE : SPECTATOR_NOT;
	cl->sess.spectatorClient = 0;
	ClientUserinfoChanged( ent - g_entities );
	ClientSpawn( ent );
}

static void PutSpectator( gentity_t *ent ) {
	PlaceClient( ent, TEAM_SPECTATOR );
}

static void PutFighter( gentity_t *ent ) {
	PlaceClient( ent, TEAM_FREE );
}

/*
================
RA3_SelectSpawnPoint

Spawn point for a client in an arena, or NULL to let the normal code choose
(maps without arenas, and spectators in the lobby).
================
*/
gentity_t *RA3_SelectSpawnPoint( gentity_t *ent, vec3_t origin, vec3_t angles ) {
	gentity_t	*spot, *best, *other;
	int			a, i;
	float		dist, d, bestDist;
	vec3_t		delta;

	if ( !RA3_Active() ) {
		return NULL;
	}
	a = ClientArena( ent );
	if ( a < 1 || a > numArenas ) {
		return NULL;
	}

	if ( ent->client->sess.sessionTeam == TEAM_SPECTATOR ) {
		if ( !arenas[a].spot ) {
			return NULL;
		}
		VectorCopy( arenas[a].spot->s.origin, origin );
		VectorCopy( arenas[a].spot->s.angles, angles );
		return arenas[a].spot;
	}

	// the spawn furthest from everyone already in the world here, so sides
	// start apart and nobody lands on anyone; random when the arena is empty
	best = NULL;
	bestDist = -1;
	spot = NULL;
	while ( ( spot = G_Find( spot, FOFS( classname ), "info_player_deathmatch" ) ) != NULL ) {
		if ( spot->arena != a ) {
			continue;
		}
		dist = -1;
		for ( i = 0; i < level.maxclients; i++ ) {
			other = &g_entities[i];
			if ( other == ent || !ClientInArena( i, a ) || !other->r.linked || other->health <= 0
				|| level.clients[i].sess.sessionTeam == TEAM_SPECTATOR ) {
				continue;
			}
			VectorSubtract( spot->s.origin, other->r.currentOrigin, delta );
			d = VectorLength( delta );
			if ( dist < 0 || d < dist ) {
				dist = d;
			}
		}
		dist = dist < 0 ? random() : dist + random();
		if ( dist > bestDist ) {
			bestDist = dist;
			best = spot;
		}
	}

	if ( !best ) {
		return NULL;
	}
	VectorCopy( best->s.origin, origin );
	origin[2] += 9;
	VectorCopy( best->s.angles, angles );
	return best;
}

/*
================
RA3_Loadout

Called from ClientSpawn for players in the world: RA3's default arena
settings (weapons 1-8, 100 health, 200 armor, full ammo).
================
*/
void RA3_Loadout( gentity_t *ent ) {
	gclient_t *cl = ent->client;

	if ( !RA3_Active() || ClientArena( ent ) < 1 || cl->sess.sessionTeam == TEAM_SPECTATOR ) {
		return;
	}

	cl->ps.stats[STAT_WEAPONS] = ( 1 << WP_GAUNTLET ) | ( 1 << WP_MACHINEGUN ) | ( 1 << WP_SHOTGUN )
		| ( 1 << WP_GRENADE_LAUNCHER ) | ( 1 << WP_ROCKET_LAUNCHER ) | ( 1 << WP_LIGHTNING )
		| ( 1 << WP_RAILGUN ) | ( 1 << WP_PLASMAGUN );

	cl->ps.ammo[WP_GAUNTLET] = -1;
	cl->ps.ammo[WP_MACHINEGUN] = 200;
	cl->ps.ammo[WP_SHOTGUN] = 100;
	cl->ps.ammo[WP_GRENADE_LAUNCHER] = 20;
	cl->ps.ammo[WP_ROCKET_LAUNCHER] = 50;
	cl->ps.ammo[WP_LIGHTNING] = 150;
	cl->ps.ammo[WP_RAILGUN] = 50;
	cl->ps.ammo[WP_PLASMAGUN] = 100;

	// bots' handicap lowers max health; arenas give everyone the same
	cl->ps.stats[STAT_MAX_HEALTH] = 100;
	ent->health = cl->ps.stats[STAT_HEALTH] = 100;
	cl->ps.stats[STAT_ARMOR] = 200;
}

/*
================
RA3_KeepArmor

Arena armor starts above max health; don't let it tick down.
================
*/
qboolean RA3_KeepArmor( gentity_t *ent ) {
	return RA3_Active() && ClientArena( ent ) > 0;
}

/*
================
RA3_BotOpponent

The nearest live fighter on the other side of this client's arena, else -1.
Bots hunt it, since arenas have no items to go for.
================
*/
int RA3_BotOpponent( int clientNum ) {
	int		a, s, i, n, best;
	float	d, bestDist;
	vec3_t	delta;

	if ( !RA3_Active() ) {
		return -1;
	}
	a = level.clients[clientNum].pers.arena;
	s = FighterSide( a, clientNum );
	if ( s < 0 ) {
		return -1;
	}
	best = -1;
	bestDist = 0;
	for ( i = 0; i < arenas[a].perSide; i++ ) {
		n = arenas[a].fighters[!s][i];
		if ( FighterOut( a, n ) ) {
			continue;
		}
		VectorSubtract( g_entities[n].r.currentOrigin, g_entities[clientNum].r.currentOrigin, delta );
		d = VectorLengthSquared( delta );
		if ( best < 0 || d < bestDist ) {
			best = n;
			bestDist = d;
		}
	}
	return best;
}

/*
================
RA3_BotHold

A fighter in the pause after a round ends. Bots hold their position and
don't treat the other side as enemies. During the countdown they already
hunt their opponent: weapons can't fire yet (PMF_HOLD_FIRE).
================
*/
qboolean RA3_BotHold( int clientNum ) {
	int a;

	if ( !RA3_Active() || clientNum < 0 || clientNum >= level.maxclients ) {
		return qfalse;
	}
	a = level.clients[clientNum].pers.arena;
	if ( FighterSide( a, clientNum ) < 0 ) {
		return qfalse;
	}
	return arenas[a].state == AS_ROUNDOVER;
}

/*
================
RA3_Teammates

Two clients fighting on the same side of an arena.
================
*/
qboolean RA3_Teammates( int c1, int c2 ) {
	int a, s;

	if ( !RA3_Active() || c1 == c2 || c1 < 0 || c2 < 0
		|| c1 >= level.maxclients || c2 >= level.maxclients ) {
		return qfalse;
	}
	a = level.clients[c1].pers.arena;
	if ( a < 1 || level.clients[c2].pers.arena != a ) {
		return qfalse;
	}
	s = FighterSide( a, c1 );
	return s >= 0 && s == FighterSide( a, c2 );
}

/*
================
RA3_TeamSkin

"red" or "blue" for a fighter in a team round, so sides can tell each other
apart; NULL otherwise (one-on-one rounds keep players' own skins).
================
*/
const char *RA3_TeamSkin( int clientNum ) {
	int a, s;

	if ( !RA3_Active() || clientNum < 0 || clientNum >= level.maxclients ) {
		return NULL;
	}
	a = level.clients[clientNum].pers.arena;
	s = FighterSide( a, clientNum );
	if ( s < 0 || ( arenas[a].perSide < 2 && !arenas[a].teams ) ) {
		return NULL;
	}
	return arenas[a].sideColor[s] ? "blue" : "red";
}

/*
================
RA3_BlockDamage

No damage across arenas, in the lobby, between teammates, or outside a
running round.
================
*/
qboolean RA3_BlockDamage( gentity_t *targ, gentity_t *attacker ) {
	int a;

	if ( !RA3_Active() || !targ->client ) {
		return qfalse;
	}
	a = ClientArena( targ );
	if ( a < 1 ) {
		return qtrue;
	}
	if ( attacker && attacker->client && attacker != targ && ClientArena( attacker ) != a ) {
		return qtrue;
	}
	if ( attacker && attacker->client && RA3_Teammates( targ - g_entities, attacker - g_entities ) ) {
		return qtrue;
	}
	return arenas[a].state == AS_COUNTDOWN || arenas[a].state == AS_ROUNDOVER;
}

/*
================
RA3_HoldRespawn

Arena players don't respawn by clicking; the arena brings them back.
================
*/
qboolean RA3_HoldRespawn( gentity_t *ent ) {
	return RA3_Active() && ClientArena( ent ) > 0;
}

/*
================
Arena list for RA3's menus
================
*/
void RA3_SendArenas( int clientNum ) {
	char	buf[MAX_STRING_CHARS];
	char	name[64];
	char	*p;
	int		a;

	if ( !RA3_Active() ) {
		return;
	}
	Com_sprintf( buf, sizeof( buf ), "arenas %i", numArenas );
	for ( a = 1; a <= numArenas; a++ ) {
		Q_strncpyz( name, arenas[a].name, sizeof( name ) );
		for ( p = name; *p; p++ ) {
			if ( *p == '"' ) {
				*p = '\'';
			}
		}
		// name, game type, players, players per team
		Q_strcat( buf, sizeof( buf ), va( " \"%s\" %i %i %i", name,
			RA3_GT_ROCKETARENA, ArenaPlayerCount( a ), arenas[a].teamSize ) );
	}
	trap_SendServerCommand( clientNum, buf );
}

// The base game's client has no arena picker yet: list arenas in the console.
static void PrintArenas( gentity_t *ent ) {
	char	buf[MAX_STRING_CHARS];
	int		a;

	Q_strncpyz( buf, "print \"Arenas (switch with \\arena <number>):\n", sizeof( buf ) );
	for ( a = 1; a <= numArenas; a++ ) {
		Q_strcat( buf, sizeof( buf ), va( "%s%2i  %s  (%iv%i, %i players)\n",
			a == ent->client->pers.arena ? S_COLOR_YELLOW : S_COLOR_WHITE,
			a, arenas[a].name, arenas[a].teamSize, arenas[a].teamSize, ArenaPlayerCount( a ) ) );
	}
	Q_strcat( buf, sizeof( buf ), S_COLOR_WHITE "\"" );
	trap_SendServerCommand( ent - g_entities, buf );
}

/*
================
BotArena

Bots can't use the menus: they go where a human is playing, else to the
arena Skirmish picked (g_arenaStart), else arena 1. Bots usually begin
before the human has finished loading, so the fallback is what counts.
================
*/
static int StartArena( void ) {
	int a = trap_Cvar_VariableIntegerValue( "g_arenaStart" );

	if ( a < 1 || a > numArenas ) {
		a = 1;
	}
	return a;
}

static int BotArena( void ) {
	int i;

	for ( i = 0; i < level.maxclients; i++ ) {
		gclient_t *cl = &level.clients[i];
		if ( cl->pers.connected == CON_CONNECTED && cl->pers.arena > 0
			&& !( g_entities[i].r.svFlags & SVF_BOT ) ) {
			return cl->pers.arena;
		}
	}
	return StartArena();
}

// A client that leaves an arena, or a new one reusing its slot, is no
// longer one of anyone's champions.
static void ForgetChampion( int clientNum ) {
	int a, i;

	for ( a = 1; a <= numArenas; a++ ) {
		for ( i = 0; i < arenas[a].numChamps; i++ ) {
			if ( arenas[a].champs[i] == clientNum ) {
				arenas[a].champs[i] = -1;
			}
		}
	}
}

/*
================
PickArenaTeam

Puts a client entering a team arena on a team: with keep, the one it asked
for (Skirmish's choice); else the smaller one, its old team on a tie.
================
*/
static void PickArenaTeam( gentity_t *ent, int a, qboolean keep ) {
	int n = ent - g_entities;
	int side = TeamSide( n );
	int red, blue;

	if ( a < 1 || a > numArenas || !arenas[a].teams ) {
		return;
	}
	arenas[a].lastJoin = level.time;
	if ( keep && side >= 0 ) {
		return;
	}
	red = ArenaTeamCount( a, 0, n, qfalse );
	blue = ArenaTeamCount( a, 1, n, qfalse );
	if ( red < blue ) {
		side = 0;
	} else if ( blue < red ) {
		side = 1;
	} else if ( side < 0 ) {
		side = 0;
	}
	ent->client->sess.arenaTeam = side ? TEAM_BLUE : TEAM_RED;
}

// "team red|blue": switch teams in a team arena, to the back of the new
// team's queue. Leaving mid-fight loses the round for your old team.
static void SetArenaTeam( gentity_t *ent, const char *name ) {
	gclient_t	*cl = ent->client;
	int			n = ent - g_entities;
	int			a = cl->pers.arena;
	int			side;

	if ( a < 1 || a > numArenas || !arenas[a].teams ) {
		trap_SendServerCommand( n, "print \"This arena has no teams: sides form each round. "
			"Use \\arena <number> to pick an arena.\n\"" );
		return;
	}
	if ( !Q_stricmp( name, "red" ) || !Q_stricmp( name, "r" ) ) {
		side = 0;
	} else if ( !Q_stricmp( name, "blue" ) || !Q_stricmp( name, "b" ) ) {
		side = 1;
	} else {
		side = TeamSide( n );
		trap_SendServerCommand( n, va( "print \"%s%sSwitch with \\team red or \\team blue.\n\"",
			side >= 0 ? va( "You're on the %s team. ", teamNames[side] ) : "",
			name[0] ? "Unknown team. " : "" ) );
		return;
	}
	if ( side == TeamSide( n ) ) {
		trap_SendServerCommand( n, va( "print \"You're already on the %s team.\n\"", teamNames[side] ) );
		return;
	}
	cl->sess.arenaTeam = side ? TEAM_BLUE : TEAM_RED;
	arenas[a].lastJoin = level.time;
	ForgetChampion( n );
	cl->pers.arenaQueueTime = level.time;
	PutSpectator( ent );
	ArenaPrint( a, va( "print \"%s" S_COLOR_WHITE " joined the %s team\n\"", cl->pers.netname, teamNames[side] ) );
}

/*
================
JoinQueueTime

A client entering an arena goes to the back of its queue, but a human goes
ahead of the bots: Skirmish adds those while the human is still loading, so
with more players than places the human would sit out the first round.
================
*/
static int JoinQueueTime( gentity_t *ent, int a ) {
	int i, best = level.time;

	if ( ent->r.svFlags & SVF_BOT ) {
		return best;
	}
	for ( i = 0; i < level.maxclients; i++ ) {
		if ( ClientInArena( i, a ) && ( g_entities[i].r.svFlags & SVF_BOT )
			&& level.clients[i].pers.arenaQueueTime <= best ) {
			best = level.clients[i].pers.arenaQueueTime - 1;
		}
	}
	return best;
}

/*
================
RA3_ClientBegin

Everyone starts in an arena: bots go where a human is, humans to the arena
Skirmish picked (g_arenaStart), else arena 1.
Called from ClientBegin before the client spawns.
================
*/
void RA3_ClientBegin( gentity_t *ent ) {
	if ( !RA3_Active() ) {
		return;
	}
	ForgetChampion( ent - g_entities );
	if ( ent->r.svFlags & SVF_BOT ) {
		ent->client->pers.arena = BotArena();
	} else {
		// Skirmish's "Start in" choice
		ent->client->pers.arena = StartArena();
	}
	arenas[ent->client->pers.arena].lastJoin = level.time;
	PickArenaTeam( ent, ent->client->pers.arena, qtrue );
	ent->client->pers.arenaQueueTime = JoinQueueTime( ent, ent->client->pers.arena );
	ent->client->pers.arenaSitOut = qfalse;
	ent->client->pers.arenaQueueShown = RA3_QUEUE_UNSENT;
	ent->client->sess.sessionTeam = TEAM_SPECTATOR;
	ent->client->sess.spectatorState = SPECTATOR_FREE;
}

// After ClientBegin: tell the client where it is.
void RA3_ClientBegun( gentity_t *ent ) {
	int a = ent->client->pers.arena;
	int side = TeamSide( ent - g_entities );

	if ( !RA3_Active() ) {
		return;
	}
	ClientUserinfoChanged( ent - g_entities );	// arena and team for the HUD
	if ( ent->r.svFlags & SVF_BOT ) {
		return;
	}
	if ( arenas[a].teams && side >= 0 ) {
		trap_SendServerCommand( ent - g_entities, va( "cp \"%s\n%s team\n\n" S_COLOR_WHITE
			"Esc > Arena to change\n\"", arenas[a].name, teamNames[side] ) );
		return;
	}
	trap_SendServerCommand( ent - g_entities, va( "cp \"%s\n\n" S_COLOR_WHITE
		"Esc > Arena to change\n\"", arenas[a].name ) );
}

static void MoveToArena( gentity_t *ent, int a );
static void ToggleSitOut( gentity_t *ent );
static void UpdateQueue( void );
static void HoldFire( void );

static qboolean HumanInArena( int a ) {
	int i;

	for ( i = 0; i < level.maxclients; i++ ) {
		if ( ClientInArena( i, a ) && !( g_entities[i].r.svFlags & SVF_BOT ) ) {
			return qtrue;
		}
	}
	return qfalse;
}

// Bots in arenas with no human follow a human into their new arena.
static void BotsFollow( int a ) {
	int i;

	for ( i = 0; i < level.maxclients; i++ ) {
		gclient_t *cl = &level.clients[i];
		if ( cl->pers.connected == CON_CONNECTED && ( g_entities[i].r.svFlags & SVF_BOT )
			&& cl->pers.arena != a && !HumanInArena( cl->pers.arena ) ) {
			MoveToArena( &g_entities[i], a );
		}
	}
}

static void MoveToArena( gentity_t *ent, int a ) {
	gclient_t *cl = ent->client;

	if ( a == cl->pers.arena ) {
		return;
	}
	ForgetChampion( ent - g_entities );
	cl->pers.arena = a;
	arenas[a].lastJoin = level.time;
	PickArenaTeam( ent, a, qfalse );
	cl->pers.arenaQueueTime = JoinQueueTime( ent, a );
	cl->pers.arenaSitOut = qfalse;
	PutSpectator( ent );

	if ( a > 0 ) {
		trap_SendServerCommand( -1, va( "print \"%s" S_COLOR_WHITE " joined %s\n\"",
			cl->pers.netname, arenas[a].name ) );
		if ( !( ent->r.svFlags & SVF_BOT ) ) {
			BotsFollow( a );
		}
	}
}

/*
================
RA3_ClientCommand

Arena commands. Returns qtrue if handled. "moveto", "leavearena" and
"arenas" are what RA3's own menus send.
================
*/
qboolean RA3_ClientCommand( gentity_t *ent, const char *cmd ) {
	char	arg[MAX_TOKEN_CHARS];
	int		row;

	if ( !RA3_Active() ) {
		return qfalse;
	}

	if ( !Q_stricmp( cmd, "moveto" ) ) {
		// the menu sends the 0-based row of the arena list
		trap_Argv( 1, arg, sizeof( arg ) );
		row = atoi( arg );
		if ( row < 0 || row >= numArenas ) {
			trap_SendServerCommand( ent - g_entities, "print \"No such arena.\n\"" );
			return qtrue;
		}
		MoveToArena( ent, row + 1 );
		return qtrue;
	}
	if ( !Q_stricmp( cmd, "leavearena" ) ) {
		MoveToArena( ent, 0 );
		return qtrue;
	}
	if ( !Q_stricmp( cmd, "arena" ) ) {
		trap_Argv( 1, arg, sizeof( arg ) );
		row = atoi( arg );
		if ( trap_Argc() < 2 ) {
			PrintArenas( ent );
		} else if ( row < 1 || row > numArenas ) {
			trap_SendServerCommand( ent - g_entities, "print \"No such arena.\n\"" );
		} else {
			MoveToArena( ent, row );
		}
		return qtrue;
	}
	if ( !Q_stricmp( cmd, "arenas" ) ) {
		RA3_SendArenas( ent - g_entities );
		return qtrue;
	}
	if ( !Q_stricmp( cmd, "sitout" ) ) {
		ToggleSitOut( ent );
		return qtrue;
	}
	if ( !Q_stricmp( cmd, "jointeam" ) ) {
		trap_Argv( 1, arg, sizeof( arg ) );
		SetArenaTeam( ent, arg );
		return qtrue;
	}
	if ( !Q_stricmp( cmd, "team" ) ) {
		trap_Argv( 1, arg, sizeof( arg ) );
		SetArenaTeam( ent, arg );
		return qtrue;
	}
	return qfalse;
}

/*
================
Rounds
================
*/
// "Name" or "Name & Name & ..." for one side.
static void SideNames( int a, int s, char *buf, int size ) {
	int i, n;

	buf[0] = 0;
	for ( i = 0; i < arenas[a].perSide; i++ ) {
		n = arenas[a].fighters[s][i];
		if ( n < 0 ) {
			continue;
		}
		if ( buf[0] ) {
			Q_strcat( buf, size, S_COLOR_WHITE " & " );
		}
		Q_strcat( buf, size, level.clients[n].pers.netname );
	}
}

// A team arena with everyone waiting on one team: the last to queue there
// changes sides, so there's a round to play. Not while players are still
// arriving: Skirmish adds its bots one at a time.
#define RA3_BALANCE_WAIT_MS	5000

static void BalanceTeams( int a ) {
	int i, side, n = -1;

	if ( level.time - arenas[a].lastJoin < RA3_BALANCE_WAIT_MS ) {
		return;
	}
	for ( side = 0; side < 2; side++ ) {
		if ( ArenaTeamCount( a, side, -1, qtrue ) >= 2 && !ArenaTeamCount( a, !side, -1, qtrue ) ) {
			break;
		}
	}
	if ( side == 2 ) {
		return;
	}
	for ( i = 0; i < level.maxclients; i++ ) {
		if ( ClientInArena( i, a ) && !level.clients[i].pers.arenaSitOut && TeamSide( i ) == side
			&& ( n < 0 || level.clients[i].pers.arenaQueueTime >= level.clients[n].pers.arenaQueueTime ) ) {
			n = i;
		}
	}
	if ( n < 0 ) {
		return;
	}
	level.clients[n].sess.arenaTeam = side ? TEAM_RED : TEAM_BLUE;
	ForgetChampion( n );
	ClientUserinfoChanged( n );
	ArenaPrint( a, va( "print \"%s" S_COLOR_WHITE " moves to the %s team to even them up\n\"",
		level.clients[n].pers.netname, teamNames[!side] ) );
}

static void StartRound( int a ) {
	arena_t		*ar = &arenas[a];
	qboolean	picked[MAX_CLIENTS];
	char		names[2][256];
	int			per, s, i, n;

	if ( ar->teams ) {
		BalanceTeams( a );
		per = ArenaTeamCount( a, 0, -1, qtrue );
		n = ArenaTeamCount( a, 1, -1, qtrue );
		if ( n < per ) {
			per = n;
		}
	} else {
		per = QueueCount( a ) / 2;
	}
	if ( per > MaxPerSide( a ) ) {
		per = MaxPerSide( a );
	}
	if ( per < 1 ) {
		return;
	}

	memset( picked, 0, sizeof( picked ) );
	ClearFighters( a );
	ar->perSide = per;

	// last round's winners stay on, as side 0 or on their team's side;
	// the queue fills the rest (in team arenas, each team's own queue)
	for ( s = 0; s < 2; s++ ) {
		i = 0;
		for ( n = 0; n < ar->numChamps && i < per && ( ar->teams || s == 0 ); n++ ) {
			int c = ar->champs[n];
			if ( c >= 0 && ClientInArena( c, a ) && !picked[c] && ( !ar->teams || TeamSide( c ) == s ) ) {
				ar->fighters[s][i++] = c;
				picked[c] = qtrue;
			}
		}
		for ( ; i < per; i++ ) {
			n = NextInQueue( a, picked, ar->teams ? s : -1 );
			if ( n < 0 ) {
				ClearFighters( a );
				return;
			}
			ar->fighters[s][i] = n;
			picked[n] = qtrue;
		}
	}
	if ( ar->teams ) {
		ar->sideColor[0] = 0;
		ar->sideColor[1] = 1;
	} else {
		ar->sideColor[0] = ar->champColor;
		ar->sideColor[1] = !ar->champColor;
	}

	ar->state = AS_COUNTDOWN;
	ar->stateTime = level.time + RA3_COUNTDOWN_MS;
	ar->lastCount = 0;

	for ( s = 0; s < 2; s++ ) {
		for ( i = 0; i < per; i++ ) {
			PutFighter( &g_entities[ar->fighters[s][i]] );
		}
	}

	SideNames( a, 0, names[0], sizeof( names[0] ) );
	SideNames( a, 1, names[1], sizeof( names[1] ) );
	{
		char	nums[64];

		nums[0] = 0;
		for ( s = 0; s < 2; s++ ) {
			for ( i = 0; i < per; i++ ) {
				Q_strcat( nums, sizeof( nums ), va( " %i", ar->fighters[s][i] ) );
			}
			if ( !s ) {
				Q_strcat( nums, sizeof( nums ), " vs" );
			}
		}
		G_LogPrintf( "RA3: arena %i round, %iv%i:%s\n", a, per, per, nums );
	}
	ArenaPrint( a, va( "print \"%s" S_COLOR_WHITE " vs %s\n\"", names[0], names[1] ) );
}

static qboolean FighterOut( int a, int n ) {
	if ( n < 0 ) {
		return qtrue;
	}
	if ( !ClientInArena( n, a ) || level.clients[n].sess.sessionTeam == TEAM_SPECTATOR ) {
		return qtrue;
	}
	return g_entities[n].health <= 0;
}

// Everyone on this side is dead or gone.
static qboolean SideOut( int a, int s ) {
	int i;

	for ( i = 0; i < arenas[a].perSide; i++ ) {
		if ( !FighterOut( a, arenas[a].fighters[s][i] ) ) {
			return qfalse;
		}
	}
	return qtrue;
}

static void EndRound( int a ) {
	arena_t	*ar = &arenas[a];
	char	names[256];
	const char *msg;

	if ( !SideOut( a, 0 ) ) {
		ar->winner = 0;
	} else if ( !SideOut( a, 1 ) ) {
		ar->winner = 1;
	} else {
		ar->winner = -1;
	}

	G_LogPrintf( "RA3: arena %i round over, winner side %i\n", a, ar->winner );
	if ( ar->winner >= 0 && ar->teams ) {
		const char *score;
		int lead = ar->score[0] - ar->score[1];

		ar->score[ar->winner]++;
		// the announcer, as when a team scores in team games: "ra3win
		// <side> <lead>", lead -1 unchanged, 0 red, 1 blue, 2 tied
		if ( ( ar->score[0] - ar->score[1] > 0 ) == ( lead > 0 )
			&& ( ar->score[0] - ar->score[1] < 0 ) == ( lead < 0 ) ) {
			lead = -1;
		} else {
			lead = ar->score[0] > ar->score[1] ? 0 : ar->score[0] < ar->score[1] ? 1 : 2;
		}
		ArenaPrint( a, va( "ra3win %i %i", ar->winner, lead ) );
		score = va( "%s %i - %i %s", teamNames[0], ar->score[0], ar->score[1], teamNames[1] );
		ArenaPrint( a, va( "cp \"%s team wins the round\n\n%s\n\"", teamNames[ar->winner], score ) );
		ArenaPrint( a, va( "print \"%s team wins the round: %s\n\"", teamNames[ar->winner], score ) );
	} else if ( ar->winner >= 0 ) {
		ar->champColor = ar->sideColor[ar->winner];
		SideNames( a, ar->winner, names, sizeof( names ) );
		msg = ar->perSide > 1 ? "win" : "wins";
		ArenaPrint( a, va( "cp \"%s" S_COLOR_WHITE " %s the round\n\"", names, msg ) );
		ArenaPrint( a, va( "print \"%s" S_COLOR_WHITE " %s the round\n\"", names, msg ) );
	} else {
		ArenaPrint( a, "cp \"Draw\n\"" );
		ArenaPrint( a, "print \"Draw\n\"" );
	}
	ar->state = AS_ROUNDOVER;
	ar->stateTime = level.time + RA3_ROUNDOVER_MS;
}

// After the pause: the winners stay on, the losers go to the back of the
// queue in the order they fought.
static void FinishRound( int a ) {
	arena_t	*ar = &arenas[a];
	int		dead[2 * RA3_MAX_TEAM];
	int		numDead = 0, k = 0;
	int		watching[2 * RA3_MAX_TEAM], numWatching = 0;
	int		s, i, n;

	ar->numChamps = 0;
	for ( s = 0; s < 2; s++ ) {
		for ( i = 0; i < ar->perSide; i++ ) {
			n = ar->fighters[s][i];
			if ( n < 0 || !ClientInArena( n, a ) ) {
				continue;
			}
			if ( s == ar->winner ) {
				ar->champs[ar->numChamps++] = n;
			} else {
				level.clients[n].pers.arenaQueueTime = level.time + k++;
			}
			if ( level.clients[n].sess.sessionTeam == TEAM_SPECTATOR ) {
				watching[numWatching++] = n;
			} else if ( g_entities[n].health <= 0 ) {
				dead[numDead++] = n;
			}
		}
	}

	// off the sides first, so spectators drop their team skins
	ClearFighters( a );
	for ( i = 0; i < numDead; i++ ) {
		CopyToBodyQue( &g_entities[dead[i]] );
		PutSpectator( &g_entities[dead[i]] );
	}
	for ( i = 0; i < numWatching; i++ ) {
		ClientUserinfoChanged( watching[i] );
	}
	ar->state = AS_IDLE;
}

// Players are still arriving: someone joined the arena moments ago, or,
// early in the map, someone is still loading. Skirmish adds its bots while
// the human loads, and the first round shouldn't start without them.
#define RA3_SETTLE_MS		2000
#define RA3_LOAD_WAIT_MS	30000

static qboolean Arriving( int a ) {
	int i;

	if ( level.time - arenas[a].lastJoin < RA3_SETTLE_MS ) {
		return qtrue;
	}
	if ( level.time - level.startTime < RA3_LOAD_WAIT_MS ) {
		for ( i = 0; i < level.maxclients; i++ ) {
			if ( level.clients[i].pers.connected == CON_CONNECTING ) {
				return qtrue;
			}
		}
	}
	return qfalse;
}

/*
A human who dies in a team round watches a living teammate until the
round is over; clicking cycles to the next one (see RA3_CanFollow). They
stay on their side, so a win still keeps them on.
*/
static int TeammateToWatch( int a, int s, int after ) {
	int i, k, n;

	for ( i = 0; i < arenas[a].perSide && arenas[a].fighters[s][i] != after; i++ ) {
	}
	for ( k = 1; k <= arenas[a].perSide; k++ ) {
		n = arenas[a].fighters[s][( i + k ) % arenas[a].perSide];
		if ( !FighterOut( a, n ) ) {
			return n;
		}
	}
	return -1;
}

static void WatchTeammates( int a ) {
	arena_t	*ar = &arenas[a];
	int		s, i, n, w;

	if ( ar->perSide < 2 ) {
		return;
	}
	for ( s = 0; s < 2; s++ ) {
		for ( i = 0; i < ar->perSide; i++ ) {
			gentity_t	*ent;
			gclient_t	*cl;

			n = ar->fighters[s][i];
			if ( n < 0 || !ClientInArena( n, a ) ) {
				continue;
			}
			ent = &g_entities[n];
			cl = ent->client;
			if ( ent->r.svFlags & SVF_BOT ) {
				continue;
			}
			if ( cl->sess.sessionTeam != TEAM_SPECTATOR ) {
				// dead: watch the team once the death has been seen
				if ( ent->health > 0 || level.time <= cl->respawnTime
					|| ( w = TeammateToWatch( a, s, n ) ) < 0 ) {
					continue;
				}
				CopyToBodyQue( ent );
				PutSpectator( ent );
			} else if ( cl->sess.spectatorState == SPECTATOR_FOLLOW
				&& !FighterOut( a, cl->sess.spectatorClient )
				&& FighterSide( a, cl->sess.spectatorClient ) == s ) {
				continue;
			} else if ( ( w = TeammateToWatch( a, s, cl->sess.spectatorClient ) ) < 0 ) {
				continue;
			}
			cl->sess.spectatorState = SPECTATOR_FOLLOW;
			cl->sess.spectatorClient = w;
		}
	}
}

static void RunArena( int a ) {
	arena_t	*ar = &arenas[a];
	int		count, n, secs;

	switch ( ar->state ) {
	case AS_IDLE:
	case AS_PRACTICE:
		count = QueueCount( a );
		if ( count >= 2 && !Arriving( a ) ) {
			StartRound( a );
		} else if ( count >= 1 ) {
			// alone, or waiting for the others: the first in line roams
			n = NextInQueue( a, NULL, -1 );
			if ( ar->state == AS_IDLE || ar->fighters[0][0] != n ) {
				int old = ar->state == AS_PRACTICE ? ar->fighters[0][0] : -1;

				ar->state = AS_PRACTICE;
				ClearFighters( a );
				ar->perSide = 1;
				ar->fighters[0][0] = n;
				// a human went ahead of the bot that was roaming
				if ( old >= 0 && ClientInArena( old, a )
					&& level.clients[old].sess.sessionTeam != TEAM_SPECTATOR ) {
					PutSpectator( &g_entities[old] );
				}
				PutFighter( &g_entities[n] );
				trap_SendServerCommand( n, "cp \"Waiting for an opponent\n\"" );
			} else if ( g_entities[n].health <= 0
				&& level.time > level.clients[n].respawnTime ) {
				CopyToBodyQue( &g_entities[n] );
				PutFighter( &g_entities[n] );
			}
		} else {
			ar->state = AS_IDLE;
			ClearFighters( a );
		}
		break;

	case AS_COUNTDOWN:
		if ( SideOut( a, 0 ) || SideOut( a, 1 ) ) {
			// a whole side left before the fight started
			EndRound( a );
			break;
		}
		if ( level.time >= ar->stateTime ) {
			ar->state = AS_FIGHT;
			ArenaPrint( a, "cp \"FIGHT!\n\"" );
			ArenaPrint( a, "ra3count 0" );
			break;
		}
		secs = ( ar->stateTime - level.time + 999 ) / 1000;
		if ( secs != ar->lastCount ) {
			ar->lastCount = secs;
			for ( n = 0; n < level.maxclients; n++ ) {
				if ( !ClientInArena( n, a ) ) {
					continue;
				}
				// team arenas: say which team, under the number
				trap_SendServerCommand( n, ar->teams && TeamSide( n ) >= 0
					? va( "cp \"%i\n\nYou're on the %s team\n\"", secs, teamNames[TeamSide( n )] )
					: va( "cp \"%i\n\"", secs ) );
				// the announcer counts the last three
				if ( secs <= 3 ) {
					trap_SendServerCommand( n, va( "ra3count %i", secs ) );
				}
			}
		}
		break;

	case AS_FIGHT:
		if ( SideOut( a, 0 ) || SideOut( a, 1 ) ) {
			EndRound( a );
		} else {
			WatchTeammates( a );
		}
		break;

	case AS_ROUNDOVER:
		if ( level.time >= ar->stateTime ) {
			FinishRound( a );
		}
		break;
	}
}

/*
================
The queue

Players waiting their turn watch the fight: they follow a fighter in
their arena, and are told their place in line ("ra3q <n>", 0 = next,
-1 = sitting out, -2 = neither). Sitting out is the only way to spectate
without taking turns.
================
*/
// A fighter in the arena to watch: alive, champions first.
static int FighterToWatch( int a ) {
	int s, i, n;

	for ( s = 0; s < 2; s++ ) {
		for ( i = 0; i < arenas[a].perSide; i++ ) {
			n = arenas[a].fighters[s][i];
			if ( !FighterOut( a, n ) ) {
				return n;
			}
		}
	}
	return -1;
}

// How many players wait ahead of this one.
static int QueuePlace( int clientNum ) {
	gclient_t	*cl = &level.clients[clientNum];
	int			a = cl->pers.arena;
	int			i, place = 0;

	for ( i = 0; i < level.maxclients; i++ ) {
		gclient_t *other = &level.clients[i];
		if ( i == clientNum || !ClientInArena( i, a ) || other->pers.arenaSitOut
			|| other->sess.sessionTeam != TEAM_SPECTATOR || FighterSide( a, i ) >= 0
			|| ( arenas[a].teams && TeamSide( i ) != TeamSide( clientNum ) ) ) {
			continue;
		}
		if ( other->pers.arenaQueueTime < cl->pers.arenaQueueTime
			|| ( other->pers.arenaQueueTime == cl->pers.arenaQueueTime && i < clientNum ) ) {
			place++;
		}
	}
	return place;
}

static void UpdateQueue( void ) {
	int i, a, n, place;

	for ( i = 0; i < level.maxclients; i++ ) {
		gentity_t	*ent = &g_entities[i];
		gclient_t	*cl = &level.clients[i];

		if ( cl->pers.connected != CON_CONNECTED ) {
			continue;
		}
		a = cl->pers.arena;
		if ( cl->sess.sessionTeam != TEAM_SPECTATOR || a < 1 || FighterSide( a, i ) >= 0 ) {
			place = RA3_QUEUE_NONE;
		} else if ( cl->pers.arenaSitOut ) {
			place = RA3_QUEUE_SITOUT;
		} else if ( ent->r.svFlags & SVF_BOT ) {
			// bots wait at the arena's camera: their AI reads the view
			// they're given, so following would confuse it
			place = QueuePlace( i );
		} else {
			place = QueuePlace( i );

			// watch the fight: keep following a fighter of this round,
			// even after they die, until the round is over
			n = cl->sess.spectatorClient;
			if ( cl->sess.spectatorState != SPECTATOR_FOLLOW || n < 0
				|| FighterSide( a, n ) < 0 || level.clients[n].sess.sessionTeam == TEAM_SPECTATOR ) {
				n = FighterToWatch( a );
				if ( n >= 0 ) {
					cl->sess.spectatorState = SPECTATOR_FOLLOW;
					cl->sess.spectatorClient = n;
				} else if ( cl->sess.spectatorState == SPECTATOR_FOLLOW ) {
					PutSpectator( ent );
				}
			}
		}

		if ( place != cl->pers.arenaQueueShown && !( ent->r.svFlags & SVF_BOT ) ) {
			trap_SendServerCommand( i, va( "ra3q %i", place ) );
		}
		cl->pers.arenaQueueShown = place;
	}
}

// Spectate by choice, out of the queue, or take turns again.
static void ToggleSitOut( gentity_t *ent ) {
	gclient_t *cl = ent->client;

	if ( cl->pers.arena < 1 ) {
		trap_SendServerCommand( ent - g_entities, "print \"Pick an arena first.\n\"" );
		return;
	}
	if ( !cl->pers.arenaSitOut ) {
		// leaving mid-fight loses the round for your side
		cl->pers.arenaSitOut = qtrue;
		PutSpectator( ent );
		trap_SendServerCommand( ent - g_entities, "cp \"Sitting out\n\n"
			S_COLOR_WHITE "Esc > Join Fight to play\n\"" );
	} else {
		cl->pers.arenaSitOut = qfalse;
		cl->pers.arenaQueueTime = level.time;
		trap_SendServerCommand( ent - g_entities, "cp \"Back in line\n\"" );
	}
}

// Nobody fires during the countdown: fighters can move into place, but a
// shot would only look like the fight had started. Bots aim, but can't fire.
static void HoldFire( void ) {
	int i, a;

	for ( i = 0; i < level.maxclients; i++ ) {
		gclient_t *cl = &level.clients[i];

		if ( cl->pers.connected != CON_CONNECTED ) {
			continue;
		}
		a = cl->pers.arena;
		if ( a >= 1 && arenas[a].state == AS_COUNTDOWN && FighterSide( a, i ) >= 0 ) {
			cl->ps.pm_flags |= PMF_HOLD_FIRE;
		} else {
			cl->ps.pm_flags &= ~PMF_HOLD_FIRE;
		}
	}
}

// Arena names and player counts for the arena menu, sent when they change.
static void UpdateArenaInfo( void ) {
	static char	last[MAX_STRING_CHARS];
	char		info[MAX_STRING_CHARS];
	int			a;

	info[0] = 0;
	Info_SetValueForKey( info, "n", va( "%i", numArenas ) );
	for ( a = 1; a <= numArenas; a++ ) {
		Info_SetValueForKey( info, va( "a%i", a ), arenas[a].name );
		Info_SetValueForKey( info, va( "p%i", a ), va( "%i", ArenaPlayerCount( a ) ) );
		if ( arenas[a].teams ) {
			// rounds won by red and blue
			Info_SetValueForKey( info, va( "t%i", a ), va( "%i %i", arenas[a].score[0], arenas[a].score[1] ) );
		}
	}
	if ( strcmp( info, last ) ) {
		Q_strncpyz( last, info, sizeof( last ) );
		trap_SetConfigstring( CS_ARENAS, info );
	}
}

void RA3_RunFrame( void ) {
	int a;

	if ( !RA3_Active() || level.intermissiontime ) {
		return;
	}
	for ( a = 1; a <= numArenas; a++ ) {
		RunArena( a );
	}
	UpdateQueue();
	HoldFire();
	UpdateArenaInfo();
}

/*
================
RA3_LostFollow

The player a spectator follows stopped fighting. The normal code would
begin the client again, which in an arena would also put it at the back
of the queue; instead it goes back to the arena's camera (and UpdateQueue
finds it someone else to watch). Returns qtrue if handled.
================
*/
qboolean RA3_LostFollow( gentity_t *ent ) {
	if ( !RA3_Active() ) {
		return qfalse;
	}
	PutSpectator( ent );
	return qtrue;
}

/*
================
RA3_CanFollow

Spectators only follow players in their own arena.
================
*/
qboolean RA3_CanFollow( gentity_t *ent, int clientNum ) {
	int a, s;

	if ( !RA3_Active() ) {
		return qtrue;
	}
	a = ent->client->pers.arena;
	if ( level.clients[clientNum].pers.arena != a ) {
		return qfalse;
	}
	// someone out of this round's fight watches their living teammates
	s = FighterSide( a, ent - g_entities );
	if ( s >= 0 && ent->client->sess.sessionTeam == TEAM_SPECTATOR ) {
		return FighterSide( a, clientNum ) == s && !FighterOut( a, clientNum );
	}
	return qtrue;
}
