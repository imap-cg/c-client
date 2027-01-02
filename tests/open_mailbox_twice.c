#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "c-client.h"

static int failure_count = 0;
static char path[32];

static void check (int is_ok,const char *driver,const char *what)
{
  printf ("%s: %s: %s\n",is_ok ? "ok" : "FAILED",driver,what);
  if (!is_ok) failure_count++;
}

/* Without the fix, the second mail_open() sends SIGUSR2 to this program. */
static void signaled (int sig)
{
  static char message[] = "FAILED: SIGUSR2 from our own process\n";
  ssize_t ignored = write (STDERR_FILENO,message,sizeof (message) - 1);
  (void) ignored;
  unlink (path);
  _exit (1);
}

static void open_twice (char *driver,char *content)
{
  MAILSTREAM *first,*second;
  int fd;

  strcpy (path,"/tmp/c-client-test-XXXXXX");
  if ((fd = mkstemp (path)) < 0) {
    perror (path);
    exit (2);
  }
  if (write (fd,content,strlen (content)) != (ssize_t) strlen (content)) {
    perror (path);
    unlink (path);
    exit (2);
  }
  close (fd);

  first = mail_open (NIL,path,NIL);
  check (first && !strcmp (first->dtb->name,driver),driver,"the mailbox opens");
  check (first && !first->rdonly,driver,"the first stream can write");
  second = mail_open (NIL,path,NIL);
  check (second && second->rdonly,driver,"the second stream is read-only");
  check (second && (second->nmsgs == 1),driver,"it has the message");
  check (first && mail_ping (first) && !first->rdonly,driver,
	 "the first stream can still write");
  if (second) mail_close (second);
  if (first) mail_close (first);
  unlink (path);
}

int main (void)
{
#include "linkage.c"

  signal (SIGUSR2,signaled);
  open_twice ("unix",
	      "From alice@example.com Mon Jan  4 10:00:00 2027\n"
	      "Subject: Hello\n\nHello Bob.\n\n");
  open_twice ("mmdf",
	      "\1\1\1\1\nFrom alice@example.com Mon Jan  4 10:00:00 2027\n"
	      "Subject: Hello\n\nHello Bob.\n\1\1\1\1\n");
  return failure_count ? 1 : 0;
}

void mm_searched (MAILSTREAM *stream,unsigned long number) {}
void mm_exists (MAILSTREAM *stream,unsigned long number) {}
void mm_expunged (MAILSTREAM *stream,unsigned long number) {}
void mm_flags (MAILSTREAM *stream,unsigned long number) {}
void mm_notify (MAILSTREAM *stream,char *string,long errflg) {}
void mm_list (MAILSTREAM *stream,int delimiter,char *name,long attributes) {}
void mm_lsub (MAILSTREAM *stream,int delimiter,char *name,long attributes) {}
void mm_status (MAILSTREAM *stream,char *mailbox,MAILSTATUS *status) {}
void mm_log (char *string,long errflg) { fprintf (stderr,"%s\n",string); }
void mm_dlog (char *string) {}
void mm_login (NETMBX *mb,char *user,char *password,long trial) { *user = *password = '\0'; }
void mm_login_method (NETMBX *mb,char *user,void *login,long trial,
		      char *method) { *user = '\0'; }
void mm_critical (MAILSTREAM *stream) {}
void mm_nocritical (MAILSTREAM *stream) {}
long mm_diskerror (MAILSTREAM *stream,long errcode,long serious) { return NIL; }
void mm_fatal (char *string) { fprintf (stderr,"%s\n",string); }
