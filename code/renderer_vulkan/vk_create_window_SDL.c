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


// the window surface needs to be createdd right after the instance creation
// because it can actually influence the physical device selection

#include "VKimpl.h"
#include "vk_instance.h"

#include "tr_cvar.h"
#include "../sdl/sdl_icon.h"
#include "glConfig.h"


#ifdef USE_INTERNAL_SDL_HEADERS
#   include "SDL3/SDL.h"
#   include "SDL3/SDL_vulkan.h"
#else
#   include <SDL3/SDL.h>
#   include <SDL3/SDL_vulkan.h>
#endif


static SDL_Window* window_sdl = NULL;


// TODO: multi display support
static cvar_t* r_displayIndex;

// render at the display's full pixel density (Retina); shared with the GL renderers
static cvar_t* r_highDPI;


/*
 * SDL3 identifies displays by SDL_DisplayID rather than by index: map
 * r_displayIndex onto the list SDL_GetDisplays() returns, falling back
 * to the primary display.
 */
static SDL_DisplayID VKimp_GetDisplay(void)
{
	SDL_DisplayID id = 0;
	int count = 0;
	SDL_DisplayID *displays;

	if( window_sdl != NULL )
	{
		id = SDL_GetDisplayForWindow( window_sdl );
		if( id != 0 )
			return id;
	}

	displays = SDL_GetDisplays( &count );
	if( displays != NULL && r_displayIndex->integer >= 0 && r_displayIndex->integer < count )
		id = displays[ r_displayIndex->integer ];
	SDL_free( displays );

	if( id == 0 )
		id = SDL_GetPrimaryDisplay();

	return id;
}


/*
 * List the window sizes that make sense for this display in r_availableModes,
 * for the video menu. Sizes are in screen points, like r_mode and
 * r_customwidth/r_customheight (and SDL display modes); fullscreen always uses
 * the desktop size, so this is the windowed list: the desktop size first,
 * then the display's other modes and some common sizes, all only if they fit
 * on the desktop (a bigger window would just be shrunk to fit). On a Retina
 * Mac the display also offers its non-Retina modes, twice the desktop size in
 * points, which this leaves out.
 */
static void VKimp_DetectAvailableModes(void)
{
	static const SDL_Point commonSizes[] = {
		{ 2560, 1440 }, { 1920, 1200 }, { 1920, 1080 }, { 1680, 1050 },
		{ 1600, 900 }, { 1440, 900 }, { 1280, 960 }, { 1280, 800 },
		{ 1280, 720 }, { 1024, 768 }, { 800, 600 }, { 640, 480 },
	};
	SDL_Point modes[ 64 ];
	int i, j, numModes = 0, numSDLModes = 0;
	char buf[ MAX_STRING_CHARS ] = { 0 };

	SDL_DisplayID display = VKimp_GetDisplay();
	if( display == 0 )
	{
		ri.Printf(PRINT_ALL, "Couldn't get display for window, no resolutions detected: %s\n", SDL_GetError() );
		return;
	}

	const SDL_DisplayMode *desktop = SDL_GetDesktopDisplayMode( display );
	if( !desktop || desktop->w <= 0 || desktop->h <= 0 )
	{
		ri.Printf(PRINT_ALL, "Couldn't get desktop mode, no resolutions detected: %s\n", SDL_GetError() );
		return;
	}

	SDL_DisplayMode **displayModes = SDL_GetFullscreenDisplayModes( display, &numSDLModes );

	// candidates: desktop, display modes, common sizes
	for( i = -1; i < numSDLModes + (int)ARRAY_LEN( commonSizes ) && numModes < (int)ARRAY_LEN( modes ); i++ )
	{
		SDL_Point m;

		if( i < 0 )
			m = (SDL_Point){ desktop->w, desktop->h };
		else if( i < numSDLModes )
		{
			if( !displayModes || !displayModes[ i ] )
				continue;
			m = (SDL_Point){ displayModes[ i ]->w, displayModes[ i ]->h };
		}
		else
			m = commonSizes[ i - numSDLModes ];

		if( m.x <= 0 || m.y <= 0 || m.x > desktop->w || m.y > desktop->h )
			continue;

		for( j = 0; j < numModes; j++ )
		{
			if( modes[ j ].x == m.x && modes[ j ].y == m.y )
				break;
		}
		if( j == numModes )
			modes[ numModes++ ] = m;
	}
	SDL_free( displayModes );

	// biggest first, after the desktop size
	for( i = 2; i < numModes; i++ )
	{
		SDL_Point m = modes[ i ];
		for( j = i; j > 1 && modes[ j - 1 ].x * modes[ j - 1 ].y < m.x * m.y; j-- )
			modes[ j ] = modes[ j - 1 ];
		modes[ j ] = m;
	}

	for( i = 0; i < numModes; i++ )
	{
		const char *newModeString = va( "%dx%d ", modes[ i ].x, modes[ i ].y );

		if( strlen( newModeString ) < sizeof( buf ) - strlen( buf ) )
			Q_strcat( buf, sizeof( buf ), newModeString );
		else
			ri.Printf(PRINT_ALL,  " Skipping mode %dx%d, buffer too small\n", modes[ i ].x, modes[ i ].y );
	}

	if( *buf )
	{
		buf[ strlen( buf ) - 1 ] = 0;
		ri.Printf(PRINT_ALL, " Available window sizes: '%s'\n", buf );
		ri.Cvar_Set( "r_availableModes", buf );
	}
}


static int VKimp_SetMode(int mode, qboolean fullscreen)
{
	int desktopW = 640, desktopH = 480, desktopHz = 60;

	SDL_WindowFlags flags = SDL_WINDOW_VULKAN;

	if ( r_allowResize->integer )
		flags |= SDL_WINDOW_RESIZABLE;

	// mode sizes are in screen points; see R_SetWinPixelSize
	if ( r_highDPI->integer )
		flags |= SDL_WINDOW_HIGH_PIXEL_DENSITY;


	ri.Printf(PRINT_ALL,  "\n...VKimp_SetMode()...\n");

	const SDL_DisplayMode *desktopMode = SDL_GetDesktopDisplayMode( VKimp_GetDisplay() );
	if( desktopMode && desktopMode->h > 0 )
    {
    	SDL_PixelFormat f = desktopMode->format;
        desktopW = desktopMode->w;
        desktopH = desktopMode->h;
        if( desktopMode->refresh_rate > 0.0f )
            desktopHz = (int)( desktopMode->refresh_rate + 0.5f );
        ri.Printf(PRINT_DEVELOPER, " bpp %i\t%s\t%i x %i, refresh_rate: %dHz\n", SDL_BITSPERPIXEL(f), SDL_GetPixelFormatName(f), desktopW, desktopH, desktopHz);
    }
    else
	{
        ri.Printf(PRINT_ALL," SDL_GetDesktopDisplayMode failed: %s\n", SDL_GetError());
        mode = 3;
        fullscreen = 0;
	}

    if(fullscreen)
    {
        // prevent crush the OS
        r_mode->integer = mode = -2;
        		
        // SDL3: with no fullscreen mode set this is borderless desktop fullscreen
        flags |= SDL_WINDOW_FULLSCREEN;
    }

    R_SetWinMode( mode, desktopW, desktopH, desktopHz );
    


    if( window_sdl != NULL )
	{
		// SDL_GetWindowPosition( window_sdl, &x, &y );
		SDL_DestroyWindow( window_sdl );
		window_sdl = NULL;
        ri.Printf(PRINT_ALL, "Existing window being destroyed\n");
	}

    int width = 640;
    int height = 480;

    R_GetWinResolution(&width, &height);

	window_sdl = SDL_CreateWindow( CLIENT_WINDOW_TITLE, width, height, flags );


	if( window_sdl )
    {
        int pixelWidth = 0, pixelHeight = 0;

        if( !fullscreen )
            SDL_SetWindowPosition( window_sdl, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED );

        SDL_SyncWindow( window_sdl );
        if( SDL_GetWindowSizeInPixels( window_sdl, &pixelWidth, &pixelHeight ) )
            R_SetWinPixelSize( pixelWidth, pixelHeight );

        VKimp_DetectAvailableModes();
        return 0;
    }

	ri.Printf(PRINT_WARNING, " Couldn't create a window: %s\n", SDL_GetError() );
    return -1;
}



/*
 * This routine is responsible for initializing the OS specific portions of Vulkan
 */
/*
 * SDL loads the Vulkan library by name, which on macOS finds it only on
 * dyld's search path: not in Homebrew's lib directory on Apple silicon, nor
 * in the app bundle, and DYLD_LIBRARY_PATH is stripped from a game started
 * from a script or from Finder. After SDL's search (and the SDL_VULKAN_LIBRARY
 * hint) try the usual places. The app bundle ships MoltenVK, which is used
 * first so that every player gets the tested version; with r_vkValidation a
 * Vulkan loader is preferred instead, since only it can load layers.
 */
static int vk_loadLibrary( void )
{
#ifdef __APPLE__
	static const char *paths[] = {
		"@executable_path/libvulkan.1.dylib",
		"@executable_path/libMoltenVK.dylib",
		"/opt/homebrew/lib/libvulkan.1.dylib",
		"/usr/local/lib/libvulkan.1.dylib",
		"/opt/homebrew/lib/libMoltenVK.dylib",
		"/usr/local/lib/libMoltenVK.dylib",
	};
	static const char *validationPaths[] = {
		"@executable_path/libvulkan.1.dylib",
		"/opt/homebrew/lib/libvulkan.1.dylib",
		"/usr/local/lib/libvulkan.1.dylib",
		"@executable_path/libMoltenVK.dylib",
		"/opt/homebrew/lib/libMoltenVK.dylib",
		"/usr/local/lib/libMoltenVK.dylib",
	};
	// also called from vk_isSupported, before R_Register creates the cvar
	const char **search = ri.Cvar_VariableIntegerValue( "r_vkValidation" ) ? validationPaths : paths;
	int i;
#endif

	if ( SDL_Vulkan_LoadLibrary( NULL ) )
		return 0;

#ifdef __APPLE__
	for ( i = 0; i < ARRAY_LEN( paths ); i++ )
	{
		if ( SDL_Vulkan_LoadLibrary( search[i] ) )
		{
			ri.Printf( PRINT_DEVELOPER, "Vulkan: loaded %s\n", search[i] );
			return 0;
		}
	}
#endif

	return -1;
}


void vk_createWindow(void)
{
	ri.Printf(PRINT_ALL, "\n...Creating window (using SDL3)...\n");

	int v = SDL_GetVersion();
	ri.Printf(PRINT_DEVELOPER, " Found SDL version %i.%i.%i\n",
		SDL_VERSIONNUM_MAJOR(v), SDL_VERSIONNUM_MINOR(v), SDL_VERSIONNUM_MICRO(v));

	r_displayIndex = ri.Cvar_Get( "r_displayIndex", "0", CVAR_ARCHIVE | CVAR_LATCH );
	r_highDPI = ri.Cvar_Get( "r_highDPI", "1", CVAR_ARCHIVE | CVAR_LATCH );

	SDL_Surface* icon = SDL_CreateSurfaceFrom(
			CLIENT_WINDOW_ICON.width,
			CLIENT_WINDOW_ICON.height,
			SDL_PIXELFORMAT_RGBA32,
			(void *)CLIENT_WINDOW_ICON.pixel_data,
			CLIENT_WINDOW_ICON.bytes_per_pixel * CLIENT_WINDOW_ICON.width );

	if (icon == NULL)
	{
		ri.Printf(PRINT_ALL, " SDL_CreateSurfaceFrom failed: %s\n", SDL_GetError() );
	}

	if (ri.Cvar_VariableIntegerValue( "com_abnormalExit" ) )
	{
		ri.Cvar_Set( "r_fullscreen", "0" );
        ri.Cvar_Set( "r_mode", "3" );
		ri.Cvar_Set( "com_abnormalExit", "0" );
	}

	// Use this function to get a mask of the specified
	// subsystems which have previously been initialized.
	// If flags is 0 it returns a mask of all initialized subsystems,
	// otherwise it returns the initialization status of the specified subsystems.
	if (0 == SDL_WasInit(SDL_INIT_VIDEO))
	{
		ri.Printf(PRINT_DEVELOPER, " Video is not initialized before, so initial it.\n");

		if (!SDL_Init(SDL_INIT_VIDEO))
		{
			ri.Printf(PRINT_ALL, " SDL_Init( SDL_INIT_VIDEO ) FAILED (%s)\n", SDL_GetError());
		}
		else
		{
			ri.Printf(PRINT_ALL, " SDL using driver \"%s\"\n", SDL_GetCurrentVideoDriver( ));
		}
	}
	else
	{
		ri.Printf(PRINT_DEVELOPER, " Video is already initialized.\n");
	}

	// SDL loads the Vulkan library itself for an SDL_WINDOW_VULKAN window,
	// by name only: load it first so that vk_loadLibrary's search applies
	if ( vk_loadLibrary() != 0 )
		ri.Error( ERR_FATAL, "Vulkan: cannot load the Vulkan library: %s", SDL_GetError() );

	if( 0 == VKimp_SetMode(r_mode->integer, r_fullscreen->integer) )
	{
		goto success;
	}
	else
	{
		ri.Printf(PRINT_ALL, " Setting r_mode=%d, r_fullscreen=%d failed, falling back on r_mode=%d\n",
				r_mode->integer, r_fullscreen->integer, 3 );

		if( 0 == VKimp_SetMode(3, qfalse) )
		{
			goto success;
		}
		else
		{
			ri.Error(ERR_FATAL, "VKimp_Init() - could not load Vulkan subsystem: %s", SDL_GetError());
		}
	}


success:

	if (icon != NULL)
	{
		SDL_SetWindowIcon( window_sdl, icon );
		SDL_DestroySurface( icon );
	}

	// This depends on SDL_INIT_VIDEO, hence having it here
	ri.IN_Init(window_sdl);
}


/*
 * The instance extensions SDL needs for the window surface.  With names
 * NULL, only returns how many there are.
 */
unsigned int vk_getRequiredInstanceExtensions(const char **names, unsigned int max)
{
	Uint32 count = 0, i;
	const char * const *exts = SDL_Vulkan_GetInstanceExtensions(&count);

	if (exts == NULL)
		ri.Error(ERR_FATAL, "SDL_Vulkan_GetInstanceExtensions(): %s", SDL_GetError());

	if (names != NULL)
	{
		if (count > max)
			count = max;
		for (i = 0; i < count; i++)
			names[i] = exts[i];
	}

	return count;
}


/*
 * Check that Vulkan can be used at all (a Vulkan library, a driver and a
 * physical device) before the renderer is chosen, so that the client can
 * fall back to another renderer instead of failing in vk_initialize().
 * Leaves SDL and the Vulkan library as it found them.
 */
qboolean vk_isSupported(void)
{
	PFN_vkGetInstanceProcAddr getInstanceProcAddr;
	PFN_vkEnumerateInstanceExtensionProperties enumerateInstanceExtensionProperties;
	PFN_vkCreateInstance createInstance;
	PFN_vkDestroyInstance destroyInstance;
	PFN_vkEnumeratePhysicalDevices enumeratePhysicalDevices;
	VkApplicationInfo appInfo;
	VkInstanceCreateInfo instanceCreateInfo;
	VkExtensionProperties *extensions;
	VkInstance instance;
	VkResult result;
	const char *portability = VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME;
	uint32_t numExtensions = 0, numDevices = 0, i;
	qboolean videoWasInit = SDL_WasInit(SDL_INIT_VIDEO) != 0;
	qboolean supported = qfalse;

	if (!videoWasInit && !SDL_InitSubSystem(SDL_INIT_VIDEO))
	{
		ri.Printf(PRINT_ALL, "Vulkan: SDL_InitSubSystem( SDL_INIT_VIDEO ) failed: %s\n", SDL_GetError());
		return qfalse;
	}

	if (vk_loadLibrary() != 0)
	{
		ri.Printf(PRINT_ALL, "Vulkan: cannot load the Vulkan library: %s\n", SDL_GetError());
		goto quit_video;
	}

	getInstanceProcAddr = (PFN_vkGetInstanceProcAddr) SDL_Vulkan_GetVkGetInstanceProcAddr();
	if (getInstanceProcAddr == NULL)
	{
		ri.Printf(PRINT_ALL, "Vulkan: cannot find vkGetInstanceProcAddr\n");
		goto unload;
	}

	enumerateInstanceExtensionProperties = (PFN_vkEnumerateInstanceExtensionProperties)
		getInstanceProcAddr(NULL, "vkEnumerateInstanceExtensionProperties");
	createInstance = (PFN_vkCreateInstance) getInstanceProcAddr(NULL, "vkCreateInstance");
	if (enumerateInstanceExtensionProperties == NULL || createInstance == NULL)
	{
		ri.Printf(PRINT_ALL, "Vulkan: cannot find the instance creation functions\n");
		goto unload;
	}

	memset(&appInfo, 0, sizeof(appInfo));
	appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
	appInfo.apiVersion = VK_MAKE_VERSION(1, 0, 0);

	memset(&instanceCreateInfo, 0, sizeof(instanceCreateInfo));
	instanceCreateInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
	instanceCreateInfo.pApplicationInfo = &appInfo;

	// As in vk_createInstance(): MoltenVK devices are only enumerated
	// with VK_KHR_portability_enumeration
	if (enumerateInstanceExtensionProperties(NULL, &numExtensions, NULL) == VK_SUCCESS && numExtensions > 0)
	{
		extensions = malloc(sizeof(VkExtensionProperties) * numExtensions);
		if (extensions != NULL &&
			enumerateInstanceExtensionProperties(NULL, &numExtensions, extensions) == VK_SUCCESS)
		{
			for (i = 0; i < numExtensions; i++)
			{
				if (!strcmp(extensions[i].extensionName, portability))
				{
					instanceCreateInfo.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
					instanceCreateInfo.enabledExtensionCount = 1;
					instanceCreateInfo.ppEnabledExtensionNames = &portability;
					break;
				}
			}
		}
		free(extensions);
	}

	result = createInstance(&instanceCreateInfo, NULL, &instance);
	if (result != VK_SUCCESS)
	{
		ri.Printf(PRINT_ALL, "Vulkan: cannot create an instance (error %d), no Vulkan driver?\n", result);
		goto unload;
	}

	destroyInstance = (PFN_vkDestroyInstance) getInstanceProcAddr(instance, "vkDestroyInstance");
	enumeratePhysicalDevices = (PFN_vkEnumeratePhysicalDevices)
		getInstanceProcAddr(instance, "vkEnumeratePhysicalDevices");

	if (enumeratePhysicalDevices != NULL &&
		enumeratePhysicalDevices(instance, &numDevices, NULL) == VK_SUCCESS && numDevices > 0)
	{
		supported = qtrue;
	}
	else
	{
		ri.Printf(PRINT_ALL, "Vulkan: no physical device found\n");
	}

	if (destroyInstance != NULL)
		destroyInstance(instance, NULL);

unload:
	SDL_Vulkan_UnloadLibrary();
quit_video:
	if (!videoWasInit)
		SDL_QuitSubSystem(SDL_INIT_VIDEO);

	return supported;
}


void vk_getInstanceProcAddrImpl(void)
{
	ri.Printf(PRINT_ALL, " *** Vulkan Initialization ***\n");
    int code = vk_loadLibrary();
    if (code) {
        ri.Error(ERR_FATAL, "Failed to load Vulkan library (code %d): %s", code, SDL_GetError());
    }
    // Create the window 

    qvkGetInstanceProcAddr = (PFN_vkGetInstanceProcAddr) SDL_Vulkan_GetVkGetInstanceProcAddr();
    if( qvkGetInstanceProcAddr == NULL)
    {
        ri.Error(ERR_FATAL, "Failed to find entrypoint vkGetInstanceProcAddr\n"); 
    }
    
    ri.Printf(PRINT_DEVELOPER,  " Get instance proc address. (using SDL3)\n");
}


void vk_destroyWindow( void )
{
	ri.Printf(PRINT_DEVELOPER, " Destroy Window Subsystem.\n");

	ri.IN_Shutdown();
	SDL_QuitSubSystem( SDL_INIT_VIDEO );

    SDL_DestroyWindow( window_sdl );
    window_sdl = NULL;
}


void vk_createSurfaceImpl(void)
{
    ri.Printf(PRINT_DEVELOPER, " Create Surface: vk.surface.\n");

    if(!SDL_Vulkan_CreateSurface(window_sdl, vk.instance, NULL, &vk.surface))
    {
        vk.surface = VK_NULL_HANDLE;
        ri.Error(ERR_FATAL, "SDL_Vulkan_CreateSurface(): %s\n", SDL_GetError());
    }
}




/*
===============
Minimize the game so that user is back at the desktop
===============
*/
void vk_minimizeWindow( void )
{
    VkBool32 toggleWorked = 1;
    ri.Printf( PRINT_ALL, " Minimizing Window (SDL). \n");

	VkBool32 isWinFullscreen = ( SDL_GetWindowFlags( window_sdl ) & SDL_WINDOW_FULLSCREEN );
    

    if( isWinFullscreen )
	{
		toggleWorked = SDL_SetWindowFullscreen( window_sdl, false );
	}

    // SDL_WM_ToggleFullScreen didn't work, so do it the slow way
    if( toggleWorked )
    {
        // ri.IN_Shutdown( );
        SDL_MinimizeWindow( window_sdl );
        // SDL_HideWindow( window_sdl );
    }
    else
    {
        ri.Printf( PRINT_ALL, " SDL_SetWindowFullscreen didn't work, so do it the slow way \n");

        ri.Cmd_ExecuteText(EXEC_APPEND, "vid_restart\n");
    }
}

/*
	if( r_fullscreen->modified )
	{
		qboolean    needToToggle;
		qboolean    sdlToggled = qfalse;

		// Find out the current state
		int fullscreen = !!( SDL_GetWindowFlags( window_sdl ) & SDL_WINDOW_FULLSCREEN );

		if( r_fullscreen->integer && ri.Cvar_VariableIntegerValue( "in_nograb" ) )
		{
			ri.Printf( PRINT_ALL, "Fullscreen not allowed with in_nograb 1\n");
			ri.Cvar_Set( "r_fullscreen", "0" );
			r_fullscreen->modified = qfalse;
		}

		// Is the state we want different from the current state?
		needToToggle = !!r_fullscreen->integer != fullscreen;

		if( needToToggle )
		{
			sdlToggled = SDL_SetWindowFullscreen( window_sdl, r_fullscreen->integer ) >= 0;

			// SDL_WM_ToggleFullScreen didn't work, so do it the slow way
			if( !sdlToggled )
				ri.Cmd_ExecuteText(EXEC_APPEND, "vid_restart\n");

			ri.IN_Restart( );
		}

		r_fullscreen->modified = qfalse;
	}
*/
