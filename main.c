#include "parser.h"
#include <sys/wait.h>
#include "signal.h"

int foreground_pid = -1;

void sigint_handler(int dummy) 
{
  if(foreground_pid > 0) {
    kill(foreground_pid, SIGTERM);
  } 
  else {
    printf("Ctrl-C catched. But currently there is no foreground process running.\n");
  }
}

void run_exec(struct execcmd *ecmd, int is_backcmd)
{ 
    int pid;
    int status;

    // if nothing to run
    if (ecmd->argv[0] == NULL)
        return;
    // fork failed
    pid = fork();
    if (pid < 0)
    {
        perror("fork failed");
        return;
    }
    // child
    if (pid == 0)
    {
	/* AK: this was a hard fix. By default, our children and shell get treated as one group by the OS.
	 * So, when CTRL+C is sent, it is sent to both the shell and the child processes. While the shell
	 * can handle CTRL+C, the child doesn't have a handler defined. We separate them so that CTRL+C
	 * only affects the shell, and not the background processes. Special thanks to Claude for finding the fix! */
        if (is_backcmd)
          setpgid(0, 0);           // child leaves the shell's group: put myself in a new group whose ID equals my own PID
        execvp(ecmd->argv[0], ecmd->argv);
        perror("exec failed");
        _exit(1);
    }

    if (!is_backcmd) {
      foreground_pid = pid;
      // parent
      waitpid(pid, &status, 0);
      foreground_pid = -1;
      if (WIFEXITED(status)) {
          if (WEXITSTATUS(status) != 0) {
              printf("Non-zero exit code (%d) detected\n", WEXITSTATUS(status));
	  }
      }
   }

   // According to project specs, we should reap any background commands after the first subsequent foreground command executes.
   // Check if any background processes need to be reaped. If so, clean them up.
   while(waitpid(-1, &status, WNOHANG) > 0) {
       if (WIFEXITED(status)) {
         if (WEXITSTATUS(status) != 0) {
           printf("Non-zero exit code (%d) detected\n", WEXITSTATUS(status));
	 }
       }
   }
}

void run_in_child(struct cmd *cmd)
{
    struct execcmd *ecmd;
    struct redircmd *rcmd;
    struct pipecmd *pcmd;
    int fd, p[2], pid1, pid2, status, flags;

    switch (cmd->type) {
    case EXEC:
	ecmd = (struct execcmd *)cmd;
	if (ecmd->argv[0] != NULL)
	{
	    execvp(ecmd->argv[0], ecmd->argv);
	    perror("exec failed");
	}
	_exit(1);
    case REDIR:
        rcmd = (struct redircmd *)cmd;
        
	flags = rcmd->mode;
	if (rcmd->fd_to_close == 1)
	    flags = flags | O_TRUNC;
	fd = open(rcmd->file, flags, 0644);
	if (fd < 0)
        {
            perror(rcmd->file);
            _exit(1);
        }
        dup2(fd, rcmd->fd_to_close);
        close(fd);
        run_in_child(rcmd->cmd);

    case PIPE:
        pcmd = (struct pipecmd *)cmd;
        pipe(p);

        pid1 = fork();
        if (pid1 == 0)
        {
            dup2(p[1], 1);
            close(p[0]);
            close(p[1]);
            run_in_child(pcmd->left);
        }

        pid2 = fork();
        if (pid2 == 0)
        {
            dup2(p[0], 0);
            close(p[0]);
            close(p[1]);
            run_in_child(pcmd->right);
        }

        close(p[0]);
        close(p[1]);
        waitpid(pid1, NULL, 0);
        waitpid(pid2, &status, 0);

	// According to project specs, we should reap any background commands after the first subsequent pipeline completes.
   	// Check if any background processes need to be reaped. If so, clean them up.
   	while(waitpid(-1, &status, WNOHANG) > 0) {
          if (WIFEXITED(status)) {
            if (WEXITSTATUS(status) != 0) {
              printf("Non-zero exit code (%d) detected\n", WEXITSTATUS(status));
	    }
          }
        }

        _exit(WIFEXITED(status) ? WEXITSTATUS(status) : 1);
    }
    _exit(1);
}

void run_fg(struct cmd *cmd, int is_backcmd)
{
    int pid, status;

    pid = fork();
    if (pid < 0)
    {
        perror("fork failed");
        return;
    }
    if (pid == 0)
    {
	if (is_backcmd) setpgid(0,0);
	signal(SIGINT, SIG_DFL);
        run_in_child(cmd);
    }
    if (!is_backcmd)
    {
      foreground_pid = pid;
      waitpid(pid, &status, 0);
      foreground_pid = -1;
      if (WIFEXITED(status) && WEXITSTATUS(status) != 0)
        printf("Non-zero exit code (%d) detected\n", WEXITSTATUS(status));
    }
}

// AK: outside functions should always pass 0 for is_backcmd. Only used for recursive calling purposes.
void runcmd(struct cmd *cmd, int is_backcmd)
{
    switch (cmd->type) {
	case EXEC:
		run_exec((struct execcmd *)cmd, is_backcmd);
		break;
	case LIST:
		struct listcmd *lcmd = (struct listcmd*)cmd;
		runcmd(lcmd->left, is_backcmd);
		runcmd(lcmd->right, is_backcmd);
		break;
	case REDIR:
	case PIPE:
		run_fg(cmd, is_backcmd);
		break;
	case BACK:
		struct backcmd *bcmd = (struct backcmd*)cmd;
		runcmd(bcmd->cmd, 1);
		break;

    }
}

void printcmd(struct cmd *cmd)
{
    struct backcmd *bcmd = NULL;
    struct execcmd *ecmd = NULL;
    struct listcmd *lcmd = NULL;
    struct pipecmd *pcmd = NULL;
    struct redircmd *rcmd = NULL;

    int i = 0;
    
    if(cmd == NULL)
    {
        PANIC("NULL addr!");
        return;
    }
    

    switch(cmd->type){
        case EXEC:
            ecmd = (struct execcmd*)cmd;
            if(ecmd->argv[0] == 0)
            {
                goto printcmd_exit;
            }

            MSG("COMMAND: %s", ecmd->argv[0]);
            for (i = 1; i < MAXARGS; i++)
            {            
                if (ecmd->argv[i] != NULL)
                {
                    MSG(", arg-%d: %s", i, ecmd->argv[i]);
                }
            }
            MSG("\n");

            break;

        case REDIR:
            rcmd = (struct redircmd*)cmd;

            printcmd(rcmd->cmd);

            if (0 == rcmd->fd_to_close)
            {
                MSG("... input of the above command will be redirected from file \"%s\". \n", rcmd->file);
            }
            else if (1 == rcmd->fd_to_close)
            {
                MSG("... output of the above command will be redirected to file \"%s\". \n", rcmd->file);
            }
            else
            {
                PANIC("");
            }

            break;

        case LIST:
            lcmd = (struct listcmd*)cmd;

            printcmd(lcmd->left);
            MSG("\n\n");
            printcmd(lcmd->right);
            
            break;

        case PIPE:
            pcmd = (struct pipecmd*)cmd;

            printcmd(pcmd->left);
            MSG("... output of the above command will be redrecited to serve as the input of the following command ...\n");            
            printcmd(pcmd->right);

            break;

        case BACK:
            bcmd = (struct backcmd*)cmd;

            printcmd(bcmd->cmd);
            MSG("... the above command will be executed in background. \n");    

            break;


        default:
            PANIC("");
    
    }
    
    printcmd_exit:

    return;
}

int main(void)
{
    static char buf[1024];

    setbuf(stdout, NULL);

    struct sigaction sa;
    sa.sa_handler = sigint_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGINT, &sa, NULL);

    // Read and run input commands.
    while(getcmd(buf, sizeof(buf)) >= 0)
    {
       	struct cmd * command;
        command = parsecmd(buf);
        runcmd(command, 0);
	// check if any background processes need to be reaped. If so, clean them up.
	int status;
	while(waitpid(-1, &status, WNOHANG) > 0) {
	    if (WIFEXITED(status)) {
      		if (WEXITSTATUS(status) != 0) {
            	    printf("Non-zero exit code (%d) detected\n", WEXITSTATUS(status));
		}
	    }

    	}

    }

    PANIC("getcmd error!\n");
    return 0;
}
