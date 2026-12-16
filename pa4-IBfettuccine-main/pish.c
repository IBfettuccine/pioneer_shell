#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
// You may not include additional header files.

#include "pish_history.h"
#define MAX_COMMAND_LENGTH 256

char *prevPwd = NULL;


/*
 * Script mode flag. If set to 0, the shell reads from stdin. If set to 1,
 * the shell reads from a file from argv[1].
 */
static int script_mode = 0;

/*
 * Prints a prompt IF NOT in script mode (see script_mode global flag).
 */
void prompt(void) {
    if (!script_mode) {
        char *working_dir = getcwd(NULL, 0);
        struct passwd *user = getpwuid(getuid());
#ifdef PISH_AUTOGRADER
        printf("%s@pish %s$\n", user->pw_name, working_dir);
#else
        printf("\e[0;35m%s@pish \e[0;34m%s\e[0m$ ", user->pw_name, working_dir);
#endif
        fflush(stdout);
        free(working_dir);
    }
}

void usage_error(void) {
    fprintf(stderr, "pish: Usage error\n");
    fflush(stderr);
}

void freeArg(struct pish_arg *arg) {
	for(int i = 0; i < arg->argc; i++) {
		free( (arg->argv)[i] );
	}
	free(arg);
}

/*
 * Break down a line of input by whitespace, and put the results into
 * a struct pish_arg to be used by other functions.
 *
 * @param command   A char buffer containing the input command
 * @param arg       Broken down args will be stored here
 */
void parse_command(char *command, struct pish_arg *arg) {

	command[strcspn(command, "\n")] = '\0';

	char *tok = strtok(command, " \t");
	int count = 0;

	//loop to run through parts in command
	while(tok != NULL) {

		//add tok to arg
		(arg->argv)[count] = strdup(tok);

		count++;
		tok = strtok(NULL, " \t");
	}

	//set argc to be count
	arg->argc = count;

	(arg->argv)[count] = NULL;
}

//returns 1 if two strings are equal and 0 if not
int strEqual(char *str1, char *str2) {
	
	if(str1 == NULL || str2 == NULL) {
		return 0;
	}

	int count = 0;
	for(int i = 0; str1[i] != '\0'; i++) {
		if(str1[i] != str2[i]) {
			return 0;
		}
		count++;
	}

	if(str2[count] != '\0') {
		return 0;
	}
	return 1;
}

/*
 * Run a command.
 *
 * Built-in commands are handled internally by the pish program.
 * Otherwise, use fork/exec to create child processes to run the program.
 *
 * If the command is empty, do nothing.
 * If NOT in script mode, add the command to history file.
 */
void run(struct pish_arg *arg) {
	//checks if arg exists and if there's an actual command
    if(arg != NULL && (arg->argv)[0] != NULL) {
		

		//add command to history file
		if(!script_mode && arg->argc != 0 && (arg->argv)[0][0] != ' ' && (arg->argv)[0][0] != '\t') {
			add_history(arg);
			//WILL NEED TO EDIT pish_history.c add_history func
		}

		char *cmd = (arg->argv)[0];

		//checks if it is built in command
		if(strEqual("cd", cmd) == 1) {

			if( (arg->argv[2]) != NULL) {
				usage_error();
				return;
			}

			if( (arg->argv)[1] == NULL) {
				usage_error();
				return;
			}

			char *loc = (arg->argv)[1];

			//go to previous directory
			if(*loc == '-') {
				
				//get current working directory
				char *temp = malloc(1024);
				char *ret = getcwd(temp, 1024);
				if(ret == NULL) {
					perror("cd");
				}
				
				//if no previous pwd then print current working directory
				if(prevPwd == NULL) {
					printf("%s\n", ret);
				} else {

					//move to previous directory
					int result = chdir(prevPwd);
					if(result == -1) {
						perror("cd");
					}

					printf("%s\n", prevPwd);

					free(prevPwd);

					//set previous directory to temp
					prevPwd = temp;
				}
			} else {

				//switch to given directory
			
				//set previous directory to current directory
				char *temp = malloc(1024);
				char *ret = getcwd(temp, 1024);
				if(ret == NULL) {
					perror("cd");
				}

				if(prevPwd != NULL) {
					free(prevPwd);
				}
				prevPwd = temp;

				//move directory
				int result = chdir(loc);
				//if fail print error
				if(result == -1) {
					perror("cd");
				}
			}
		} else if(strEqual("exit", cmd) == 1) {
			if( (arg->argv)[1] != NULL ) {
				usage_error();
				return;
			}

			exit(EXIT_SUCCESS);

		} else if(strEqual("history", cmd) == 1) {
			//PROBABLY NEED TO EDIT pish_history.c FUNCTIONS TO ACTUALLY CLEAR/PRINT HISTORY

			//clear history
			if(strEqual( (arg->argv)[1], "-c") == 1) {
				if( (arg->argv)[2] != NULL) {
					usage_error();
					return;
				}

				clear_history();

			} else if ( (arg->argv)[1] != NULL) {
				usage_error();
				return;
			} else {
				//print history
				print_history();
			}

		} else {
			//if not built in command

			pid_t pid = fork();

			if(pid == 0) {
				//child
				execvp( (arg->argv)[0], arg->argv);
				perror( (arg->argv)[0] );
				exit(1);
			} else if (pid < 0) {
				perror("fork");
			} else {
				wait(NULL);
				//printf("parent done waiting");
			}
		}

	}
}

/*
 * The main loop of pish. Repeat until the "exit" command or EOF:
 * 1. Print the prompt
 * 2. Read command from fp (which can be stdin or a script file)
 * 3. Execute the command
 *
 * Assume that each command never exceeds MAX_COMMAND_LENGTH-1 chars.
 */
int pish(FILE *fp) {
	struct pish_arg *pArg = calloc(1, sizeof(struct pish_arg));
    //char *line = malloc(sizeof(char) * 256);
	char line[256] = "";
	char *cwd = malloc(1024);

	//char *login = getlogin();
	getcwd(cwd, 1024);

	if(cwd == NULL) {
		printf("problem with and cwd");
	}

	if(fp == stdin) {
		printf("student@pish %s$\n", cwd);
		fflush(stdout);
	}

	while(fgets(line, 256, fp) != NULL) {
		parse_command(line, pArg);
		
		run(pArg);
		for(int i = 0; i < pArg->argc; i++) {
			free(pArg->argv[i]);
		}

		//login = getlogin();
		getcwd(cwd, 1024);
		if(cwd == NULL) {
			printf("problem with and cwd");
		}
		if(fp == stdin) {
			printf("student@pish %s$\n", cwd);
			fflush(stdout);
		}

		strcpy(line, "");
	}

	//free(line);
	//freeArg(pArg);
	free(cwd);
	free(pArg);

    return 0;
}



char* litToLine(char *literal, int len) {
	char *line = malloc(sizeof(char) * len);
	for(int i = 0; i < len; i++) {
		line[i] = literal[i];
	}
	return line;
}


/*
 * The entry point of the pish program.
 *
 * - If the program is called with no additional arguments (like "./pish"),
 *   process commands from stdin.
 * - If the program is called with one additional argument
 *   (like "./pish script.sh"), process commands from the file specified by the
 *   additional argument under script mode.
 * - If there are more arguments, call usage_error() and exit with status 1.
 */
int main(int argc, char *argv[]) {

	clear_history(); 

    if(argc == 1) {
		//read from stdin
		pish(stdin);
	} else if(argc > 2) {
		//bad arguments
		usage_error();
		return EXIT_FAILURE;
	} else {
		//read from file
		char *filename = argv[1];
		FILE *fp = fopen(filename, "r");
		if(fp == NULL) {
			perror(filename);
			return EXIT_FAILURE;
		}

		script_mode = 1;

		pish(fp);
		if(prevPwd != NULL) {
			free(prevPwd);
		}
		fclose(fp);
	}
	
	/*
	struct pish_arg *pArg= malloc(sizeof(struct pish_arg));
	char *literal = "cd ..";
	char *line = litToLine(literal, 7);
    
	//	char *tok = strtok(line, " ");

	//ran through gdb and seemed to work
	parse_command(line, pArg);

	run(pArg);

	*/

	clear_history();

	return EXIT_SUCCESS;
}
