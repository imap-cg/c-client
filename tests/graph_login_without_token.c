#include <stdio.h>
#include <string.h>
#include "c-client.h"

#define GRAPH "{graph.microsoft.com/graph/user=alice}"
#define GRAPH_SEND_MAIL 14	/* GraphSendMail in graph.c: open without a login */

static int failure_count = 0;
static int open_connection_count = 0;
static char *token = NIL;	/* NIL if the user cancels the login */

static void check (int is_ok,const char *what)
{
  printf ("%s: %s\n",is_ok ? "ok" : "FAILED",what);
  if (!is_ok) failure_count++;
}

/* A connection that fails as soon as something is sent. */
static void *fake_open (char *host,char *service,unsigned long port)
{
  open_connection_count++;
  return fs_get (1);
}
static char *fake_getline (void *stream) { return NIL; }
static long fake_getbuffer (void *stream,unsigned long size,char *buffer)
{ return NIL; }
static long fake_soutr (void *stream,char *string) { return NIL; }
static long fake_sout (void *stream,char *string,unsigned long size)
{ return NIL; }
static void fake_close (void *stream)
{
  open_connection_count--;
  fs_give (&stream);
}
static char *fake_host (void *stream) { return "graph.microsoft.com"; }
static unsigned long fake_port (void *stream) { return 443; }
static char *fake_getsize (void *stream,unsigned long size) { return NIL; }

static NETDRIVER fake_driver = {
  fake_open,NIL,fake_getline,fake_getbuffer,fake_soutr,fake_sout,fake_close,
  fake_host,fake_host,fake_port,fake_host,fake_getsize
};

static MAILSTREAM *open_without_login (void)
{
  MAILSTREAM *stream;
  mail_parameters (NIL,SET_GRAPHOPENOPERATION,(void *) GRAPH_SEND_MAIL);
  stream = mail_open (NIL,GRAPH "INBOX",NIL);
  check (stream != NIL,"a stream to send mail opens without a login");
  return stream;
}

int main (void)
{
  MAILSTREAM *stream;
#include "linkage.c"

  mail_parameters (NIL,SET_SSLDRIVER,(void *) &fake_driver);
  check (!mail_open (NIL,GRAPH "INBOX",NIL),"INBOX does not open");
  check (!mail_open (NIL,GRAPH "Custom",NIL),"a folder does not open");
  check (!mail_open (NIL,GRAPH "Custom/Sub",NIL),"a subfolder does not open");

  if ((stream = open_without_login ()) != NIL) {
    check (!mail_create (stream,GRAPH "New"),"a folder is not created");
    mail_close (stream);
  }
  if ((stream = open_without_login ()) != NIL) {
    check (!mail_create (stream,GRAPH "Custom/New"),
	   "a subfolder is not created");
    mail_close (stream);
  }
  if ((stream = open_without_login ()) != NIL) {
    mail_list (stream,GRAPH,"%");
    check (T,"the list of folders ends");
    mail_close (stream);
  }
  check (!open_connection_count,"each connection is closed");

  token = "token";
  check (!mail_open (NIL,GRAPH "Custom",NIL),
	 "a folder does not open when the connection breaks");
  check (!open_connection_count,"that connection is closed once");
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
		      char *method)
{
  strcpy (user,token ? "alice" : "");
  if (token) ((OAUTH2_S *) login)->access_token = cpystr (token);
}
void mm_critical (MAILSTREAM *stream) {}
void mm_nocritical (MAILSTREAM *stream) {}
long mm_diskerror (MAILSTREAM *stream,long errcode,long serious) { return NIL; }
void mm_fatal (char *string) { fprintf (stderr,"%s\n",string); }
