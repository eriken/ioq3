/*
The code in this file is in the public domain. The rest of ioquake3
is licensed under the GPLv2. Do not mingle code, please!
*/

#ifdef USE_AUTOUPDATER
#  ifndef AUTOUPDATER_BIN
#    error The build system should have defined AUTOUPDATER_BIN
#  endif

#    include <unistd.h>

#  include <stdio.h>
#  include <string.h>

void Sys_LaunchAutoupdater(int argc, char **argv)
{
	int updater_pipes[2];
	if (pipe(updater_pipes) == 0)
	{
		pid_t pid = fork();
		if (pid == -1)  /* failure, oh well. */
		{
			close(updater_pipes[0]);
			close(updater_pipes[1]);
		}
		else if (pid == 0)  /* child process */
		{
			close(updater_pipes[1]);  /* don't need write end. */
			if (dup2(updater_pipes[0], 3) != -1)
			{
				char pidstr[64];
				char *ptr = strrchr(argv[0], '/');
				if (ptr)
					*ptr = '\0';
				if (chdir(argv[0]) == -1) {
					_exit(1);  /* oh well. */
				}
				if (chdir("../..") == -1) {  /* put this at base of app bundle so paths make sense later. */
					_exit(1);  /* oh well. */
				}
				snprintf(pidstr, sizeof (pidstr), "%lld", (long long) getppid());
				execl(AUTOUPDATER_BIN, AUTOUPDATER_BIN, "--waitpid", pidstr, NULL);
			}
			_exit(0);  /* oh well. */
		}
		else   /* parent process */
		{
			/* leave the write end open until we terminate so updater can block on it. */
			close(updater_pipes[0]);
		}
	}
}

#endif /* USE_AUTOUPDATER */
