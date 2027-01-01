#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "c-client.h"

static int failure_count = 0;

static void check (int is_ok,const char *description)
{
  printf ("%s: %s\n",is_ok ? "ok" : "FAILED",description);
  if (!is_ok) failure_count++;
}

static int contents_match (const char *path,const char *expected)
{
  char line[128];
  FILE *file = fopen (path,"r");
  int matched;
  if (!file) return 0;
  matched = fgets (line,sizeof (line),file) && !strcmp (line,expected) &&
    getc (file) == EOF && !ferror (file);
  fclose (file);
  return matched;
}

int main (void)
{
  char directory[] = "newsrc-test-XXXXXX";
  char path[sizeof (directory) + sizeof ("/missing/newsrc")];
  char mailbox[] = "{127.0.0.1/nntp}test.group";

#include "linkage.c"

  if (!mkdtemp (directory)) {
    perror ("mkdtemp");
    return 1;
  }

  /* The parent directory does not exist, so creation must fail. */
  snprintf (path,sizeof (path),"%s/missing/newsrc",directory);
  mail_parameters (NIL,SET_NEWSRC,path);
  check (mail_subscribe (NIL,mailbox) == NIL,
         "subscribing returns NIL when newsrc cannot be created");
  check (mail_unsubscribe (NIL,mailbox) == NIL,
         "unsubscribing returns NIL when newsrc cannot be created");

  /* A writable path must still create and update the subscription file. */
  snprintf (path,sizeof (path),"%s/newsrc",directory);
  mail_parameters (NIL,SET_NEWSRC,path);
  check (mail_subscribe (NIL,mailbox) != NIL,"subscribing creates newsrc");
  check (contents_match (path,"test.group: \n"),"newsrc records subscription");
  check (mail_unsubscribe (NIL,mailbox) != NIL,"unsubscribing updates newsrc");
  check (contents_match (path,"test.group! \n"),"newsrc records unsubscription");

  unlink (path);
  rmdir (directory);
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
void mm_critical (MAILSTREAM *stream) {}
void mm_nocritical (MAILSTREAM *stream) {}
long mm_diskerror (MAILSTREAM *stream,long errcode,long serious) { return NIL; }
void mm_fatal (char *string) { fprintf (stderr,"%s\n",string); }
