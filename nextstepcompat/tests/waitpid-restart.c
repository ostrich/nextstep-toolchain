/* Exercise both restart choices through the installed waitpid group paths. SPDX-License-Identifier: 0BSD */
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>

static volatile sig_atomic_t caught;
static void handle(int sig) { (void)sig; caught=1; }
static int test(int separate,int restart)
{
    struct sigaction action;
    pid_t parent=getpid(), kid;
    int word=0x7890, status, r, e, selector;
    char c;
    int ready[2];
    caught=0;
    memset(&action,0,sizeof action);
    sigemptyset(&action.sa_mask);
    action.sa_handler=handle;
    action.sa_flags=restart ? SA_RESTART : 0;
    if (sigaction(SIGUSR1,&action,0) || pipe(ready)) return 1;
    kid=fork();
    if (kid<0) return 2;
    if (!kid) {
        close(ready[0]);
        if (separate && setpgrp(0,getpid())) _exit(10);
        if (write(ready[1],"r",1)!=1) _exit(11);
        close(ready[1]);
        sleep(1);
        if (getppid()==parent) kill(parent,SIGUSR1);
        sleep(1);
        _exit(23);
    }
    close(ready[1]);
    if (read(ready[0],&c,1)!=1) { wait4(kid,&word,0,0); return 3; }
    close(ready[0]);
    selector=separate ? -kid : 0;
    errno=0;
    r=waitpid(selector,&word,0);
    e=errno;
    status=caught && (restart ? (r==kid && word==0x1700) :
                              (r==-1 && e==EINTR && word==0x7890));
    if (r<0 && e==EINTR) r=waitpid(selector,&word,0);
    status=status && r==kid && word==0x1700;
    printf("%s %s group, SA_RESTART=%d, interrupted=%d, exit=%d\n",
           status?"PASS":"FAIL",separate?"other":"own",restart,e==EINTR,WEXITSTATUS(word));
    return !status;
}
int main(void)
{
    alarm(24);
    for(int g=0;g<2;g++) for(int s=0;s<2;s++) if(test(g,s)) return 4;
    alarm(0);
    return 0;
}
