/* Exercise the installed public interfaces. SPDX-License-Identifier: 0BSD */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <errno.h>
#include <fnmatch.h>
#include <libgen.h>
#include <stdint.h>
#include <ctype.h>
#include <search.h>
static int cmp(const void *a,const void *b) {
    return *(const int *)a-*(const int *)b;
}
static int tests, failures;
#define TEST(expr) do { tests++; if (!(expr)) { failures++; printf("FAIL %s\n",#expr); } } while(0)
int main(void) {
    char b[16]="x", p[]="/one/two///", d[]="/one/two///", root[]="///", blank[]="";
    char hay[]={'x',0,'b','c','d','e','f','g','h'};
    wchar_t w[12];
    TEST(strlcpy(b,"three",0)==5 && b[0]=='x');
    TEST(strlcpy(b,"three",4)==5 && !strcmp(b,"thr"));
    TEST(strlcat(b,"ee!",6)==6 && !strcmp(b,"three"));
    TEST(strlcat(b,"!",2)==3 && !strcmp(b,"three"));
    TEST(stpncpy(b,"a",5)==b+1 && !memcmp(b,"a\0\0\0\0",5));
    TEST(stpncpy(b,"abcd",3)==b+3 && !memcmp(b,"abc",3));
    TEST(memmem(hay,sizeof hay,"\0bc",3)==hay+1);
    TEST(memmem(hay,sizeof hay,"bcdefgh",7)==hay+2);
    TEST(memmem(hay,sizeof hay,"",0)==hay);
    TEST(!memmem(hay,sizeof hay,"cdefgh!",7));
    TEST(!strcmp(basename(p),"two"));
    TEST(!strcmp(dirname(d),"/one"));
    TEST(!strcmp(dirname(root),"/"));
    TEST(!strcmp(basename(blank),"."));
    TEST(isblank(' ') && isblank('\t') && !isblank('\n') && !isblank(EOF));
    for (size_t i=0; i<4; i++) {
        char source[80], dest[80];
        memset(source,'a',sizeof source);
        source[65]=0;
        memset(dest,'b',sizeof dest);
        TEST(strlcpy(dest+i,source+i,41)==65-i && dest[i+40]==0 && dest[i+41]=='b');
        TEST(stpncpy(dest+i,source+i,72)==dest+65 && !dest[i+71] && dest[i+72]=='b');
    }
    char *a=reallocarray(0,8,2);
    TEST(a!=0);
    if(a) {
        a[0]='A'; errno=0;
        void *q=reallocarray(a, SIZE_MAX,2);
        TEST(!q && errno==ENOMEM && a[0]=='A');
        free(q?q:a);
    }
    char opts[]="size=4,trace", *opt=opts, *value, *keys[]={"size","trace",0};
    TEST(getsubopt(&opt,keys,&value)==0 && !strcmp(value,"4"));
    TEST(getsubopt(&opt,keys,&value)==1 && value==0 && !*opt);
    TEST(wcpcpy(w,L"Ab")==w+2 && !wcscmp(w,L"Ab"));
    TEST(wcpncpy(w,L"B",4)==w+1 && !w[1] && !w[3]);
    TEST(wcpncpy(w,L"abc",2)==w+2 && w[1]=='b');
    TEST(!wcscasecmp(L"MiXeD",L"mixed"));
    TEST(!wcsncasecmp(L"AbC",L"abD",2) && wcsncasecmp(L"ABC",L"abd",3)<0);
    TEST(strnlen("abc",SIZE_MAX)==3);
    TEST(strnlen("abc",SIZE_MAX-1)==3);
    TEST(strnlen("abc",2)==2);
    TEST(!fnmatch("*c","abc",0));
    TEST(!fnmatch("src/*.[ch]","src/next.c",FNM_PATHNAME));
    TEST(fnmatch("src/*.c","src/a/b.c",FNM_PATHNAME)==FNM_NOMATCH);
    TEST(fnmatch("*",".hidden",FNM_PERIOD)==FNM_NOMATCH);
    TEST(!fnmatch("[[:digit:]]?","7a",0));
    TEST(!fnmatch("a\\*","a*",0));
    TEST(fnmatch("a\\*","a*",FNM_NOESCAPE)==FNM_NOMATCH);
    TEST(!fnmatch("ReadMe","README",FNM_IGNORECASE));
    TEST(!fnmatch("?","\351",0));
    TEST(!fnmatch("*\351","abc\351",0));
    for (unsigned i=128; i<=255; i++) {
        char pat[]="*x", text[]="abcx", range[]="[x]";
        pat[1]=text[3]=range[1]=(char)i;
        TEST(!fnmatch(pat,text,0) && !fnmatch(pat+1,text+3,0));
        TEST(!fnmatch(range,text+3,0) && fnmatch(pat,"abcx",0)==FNM_NOMATCH);
    }
    int nums[4]={1,2}, key=3; size_t len=2;
    TEST(!lfind(&key,nums,&len,sizeof key,cmp) && len==2);
    TEST(lsearch(&key,nums,&len,sizeof key,cmp)==nums+2 && len==3 && nums[2]==3);
    TEST(lsearch(&key,nums,&len,sizeof key,cmp)==nums+2 && len==3);
    printf("Portable libc, 16 interfaces, %d checks, %d failures\n",tests,failures);
    return failures!=0;
}
