#include <arpa/inet.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include "c-client.h"

static char *entered_password;

static void serve_pop3 (int listener)
{
  char line[256];
  char *reply;
  int connection;
  while ((connection = accept (listener,NULL,NULL)) >= 0) {
    FILE *commands = fdopen (connection,"r");
    dprintf (connection,"+OK\r\n");
    while (fgets (line,sizeof (line),commands)) {
      reply = "+OK\r\n";
      if (!strcmp (line,"CAPA\r\n")) reply = "+OK\r\nSASL PLAIN\r\n.\r\n";
      else if (!strcmp (line,"STAT\r\n")) reply = "+OK 0 0\r\n";
      else if (!strcmp (line,"LIST\r\n")) reply = "+OK\r\n.\r\n";
      else if (!strncmp (line,"AUTH ",5) &&
	       strcmp (line,"AUTH PLAIN AGFsaWNlAHNlY3JldA==\r\n"))
	reply = "-ERR\r\n";
      dprintf (connection,"%s",reply);
    }
    fclose (commands);
  }
}

static int can_open (char *mailbox,char *password)
{
  MAILSTREAM *stream;
  entered_password = password;
  stream = mail_open (NIL,mailbox,NIL);
  if (stream) mail_close (stream);
  return stream != NIL;
}

int main (void)
{
  struct sockaddr_in address = { .sin_family = AF_INET };
  socklen_t address_length = sizeof (address);
  char mailbox[MAILTMPLEN];
  int is_accepted,is_rejected,is_cancelled;
  int listener = socket (AF_INET,SOCK_STREAM,0);
  pid_t server;

#include "linkage.c"

  address.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
  if (bind (listener,(struct sockaddr *) &address,sizeof (address)) ||
      listen (listener,1) ||
      getsockname (listener,(struct sockaddr *) &address,&address_length) ||
      (server = fork ()) < 0) {
    perror ("POP3 server");
    return 1;
  }
  if (!server) {
    alarm (60);
    serve_pop3 (listener);
    return 0;
  }
  close (listener);
  sprintf (mailbox,"{127.0.0.1:%d/pop3/notls/user=alice}INBOX",
	   ntohs (address.sin_port));
  is_accepted = can_open (mailbox,"secret");
  is_rejected = !can_open (mailbox,"wrong");
  is_cancelled = !can_open (mailbox,"");
  kill (server,SIGKILL);
  printf ("%s: the right password is accepted\n",is_accepted ? "ok" : "FAILED");
  printf ("%s: a wrong password is rejected\n",is_rejected ? "ok" : "FAILED");
  printf ("%s: an empty password cancels the login\n",
	  is_cancelled ? "ok" : "FAILED");
  return is_accepted && is_rejected && is_cancelled ? 0 : 1;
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
void mm_login (NETMBX *mb,char *user,char *password,long trial)
{
  strcpy (user,"alice");
  strcpy (password,entered_password);
}
void mm_critical (MAILSTREAM *stream) {}
void mm_nocritical (MAILSTREAM *stream) {}
long mm_diskerror (MAILSTREAM *stream,long errcode,long serious) { return NIL; }
void mm_fatal (char *string) { fprintf (stderr,"%s\n",string); }
