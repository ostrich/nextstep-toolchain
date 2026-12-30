/* Test waitpid using two groups of children. SPDX-License-Identifier: 0BSD */
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <signal.h>
#include <stdio.h>
#include <errno.h>


static int failures;
static void check(int ok, const char *test) {
    printf("%s %s\n",ok?"PASS":"FAIL",test);
    failures += !ok;
}

int main(void) {
    int rd[2], go[2], r, s = 0x1234, e;
    char c;
    int group=getpgrp();
    alarm(12);
    if (group <= 0 || pipe(rd) || pipe(go)) return 2;
    int other=fork();
    if (other < 0) return 3;
    if (other == 0) {
        close(rd[0]); close(go[1]);
        if (setpgrp(0,getpid()) || getpgrp()!=getpid()) _exit(10);
        if (write(rd[1],"r",1)!=1) _exit(11);
        close(rd[1]);
        if (read(go[0],&c,1)!=1) _exit(12);
        _exit(23);
    }
    close(rd[1]); close(go[0]);
    if (read(rd[0],&c,1)!=1) {
        close(go[1]); wait4(other,&s,0,0); return 4;
    }
    close(rd[0]);
    errno=0;
    r=waitpid(0,&s,WNOHANG); e=errno;
    printf("own group before second fork result=%d errno=%d\n",r,e);
    check(r==-1 && e==ECHILD,"unrelated live child excluded");
    r=waitpid(-other,&s,WNOHANG);
    check(r==0 && s==0x1234,"matching child still running, caller status preserved");
    int own=fork();
    if (own==0) _exit(37);
    if (own<0) { close(go[1]); wait4(other,&s,0,0); return 5; }
    r=waitpid(0,&s,0);
    printf("own group matched=%d status=%x\n",r==own,s);
    check(r==own && !(s & ~0xffff) && WIFEXITED(s) && WEXITSTATUS(s)==37,"caller group selected");
    if (r!=own) wait4(own,&s,0,0);
    if (kill(other,SIGSTOP)) return 7;
    r=waitpid(-other,&s,WUNTRACED);
    check(r==other && WIFSTOPPED(s) && WSTOPSIG(s)==SIGSTOP,"named group stopped");
    if (kill(other,SIGCONT)) return 8;
    if(write(go[1],"x",1)!=1) return 6;
    close(go[1]);
    r=waitpid(-other,&s,0);
    printf("separate group matched=%d status=%x\n",r==other,s);
    check(r==other && !(s & ~0xffff) && WIFEXITED(s) && WEXITSTATUS(s)==23,"specific other group selected");
    if (r!=other) wait4(other,&s,0,0);
    errno=0; r=waitpid(-other,0,WNOHANG); e=errno;
    check(r==-1 && e==ECHILD,"group exhausted");
    own=fork();
    if (own==0) { kill(getpid(),SIGTERM); _exit(11); }
    if (own<0) return 9;
    r=waitpid(0,&s,0);
    check(r==own && WIFSIGNALED(s) && WTERMSIG(s)==SIGTERM,"caller group signal exit");
    if (r!=own) wait4(own,&s,0,0);
    own=fork();
    if (own==0) _exit(0);
    if (own<0) return 10;
    s=0x1234;
    r=waitpid(0,&s,WUNTRACED);
    check(r==own && s==0,"caller group clean exit");
    if (r!=own) wait4(own,&s,0,0);
    alarm(0);
    return failures!=0;
}
