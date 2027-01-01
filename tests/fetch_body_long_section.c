#include <stdio.h>
#include <string.h>
#include "c-client.h"

static int failure_count = 0;

static void check (int is_ok,const char *description)
{
  printf ("%s: %s\n",is_ok ? "ok" : "FAILED",description);
  if (!is_ok) failure_count++;
}

int main (int argc,char *argv[])
{
  MAILSTREAM *stream;
  char section[1100];
  char *body;
  unsigned long body_length = 0xbeef;

  if (argc != 2) {
    fprintf (stderr,"Usage: %s MAILBOX_FILE\n",argv[0]);
    return 2;
  }

#include "linkage.c"

  stream = mail_open (NIL,argv[1],OP_READONLY);
  check (stream != NIL,"the mailbox opens");
  if (!stream) return 1;

  memset (section,'1',sizeof (section) - 1);
  section[sizeof (section) - 1] = '\0';

  body = mail_fetchbody_full (stream,1,section,&body_length,FT_PEEK);
  check (body_length == 0,"the returned length is zero for an over-long section");
  check (body && !*body,"the returned body is the empty string");

  mail_close (stream);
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
