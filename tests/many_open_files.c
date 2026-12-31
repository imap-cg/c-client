#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/resource.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#ifdef WITH_TLS
#include <openssl/ssl.h>
#endif
#include "c-client.h"

#define SKIPPED 77

static int failure_count = 0;

static void check (int is_ok,const char *connection,const char *what)
{
  printf ("%s: %s, %s\n",is_ok ? "ok" : "FAILED",connection,what);
  if (!is_ok) failure_count++;
}

#ifdef WITH_TLS
static SSL *accept_tls (int client)
{
  SSL_CTX *context = SSL_CTX_new (TLS_server_method ());
  EVP_PKEY_CTX *key_context = EVP_PKEY_CTX_new_id (EVP_PKEY_RSA,NULL);
  EVP_PKEY *key = NULL;
  X509 *certificate = X509_new ();
  SSL *tls;

  EVP_PKEY_keygen_init (key_context);
  EVP_PKEY_keygen (key_context,&key);
  X509_gmtime_adj (X509_getm_notBefore (certificate),0);
  X509_gmtime_adj (X509_getm_notAfter (certificate),3600);
  X509_set_pubkey (certificate,key);
  X509_sign (certificate,key,EVP_sha256 ());
  SSL_CTX_use_certificate (context,certificate);
  SSL_CTX_use_PrivateKey (context,key);
  tls = SSL_new (context);
  SSL_set_fd (tls,client);
  return (SSL_accept (tls) == 1) ? tls : NULL;
}

static void echo_tls (int client)
{
  char buffer[64];
  int length;
  SSL *tls = accept_tls (client);
  if (!tls) return;
  SSL_write (tls,"ready\r\n",7);
  while ((length = SSL_read (tls,buffer,sizeof (buffer))) > 0)
    SSL_write (tls,buffer,length);
}
#endif

static void echo (int client)
{
  char buffer[64];
  ssize_t length;
  send (client,"ready\r\n",7,0);
  while ((length = recv (client,buffer,sizeof (buffer),0)) > 0)
    send (client,buffer,length,0);
}

static pid_t start_server (void (*serve) (int client),unsigned int *port)
{
  struct sockaddr_in address;
  socklen_t address_length = sizeof (address);
  pid_t server;
  int listener = socket (AF_INET,SOCK_STREAM,0);

  memset (&address,0,sizeof (address));
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
  if (bind (listener,(struct sockaddr *) &address,sizeof (address)) ||
      listen (listener,1) ||
      getsockname (listener,(struct sockaddr *) &address,&address_length))
    return -1;
  *port = ntohs (address.sin_port);
  if (!(server = fork ())) {
    alarm (30);
    serve (accept (listener,NULL,NULL));
    _exit (0);
  }
  close (listener);
  return server;
}

static int open_files_past_select_limit (void)
{
  int descriptor;
  while ((descriptor = open ("/dev/null",O_RDONLY)) >= 0)
    if (descriptor >= FD_SETSIZE) return 1;
  return 0;
}

static double monotonic_seconds (void)
{
  struct timespec now;
  clock_gettime (CLOCK_MONOTONIC,&now);
  return now.tv_sec + now.tv_nsec / 1e9;
}

static void handle_alarm (int signal_number) {}

static void send_alarm_every (int milliseconds)
{
  struct sigaction action;
  struct itimerval interval;

  memset (&action,0,sizeof (action));
  action.sa_handler = handle_alarm;
  sigaction (SIGALRM,&action,NULL);
  interval.it_interval.tv_sec = 0;
  interval.it_interval.tv_usec = milliseconds * 1000;
  interval.it_value = interval.it_interval;
  setitimer (ITIMER_REAL,&interval,NULL);
}

static void check_connection (const char *connection,const char *flags,
			      void (*serve) (int client))
{
  NETMBX mailbox;
  NETSTREAM *stream;
  char name[MAILTMPLEN],buffer[6],*line;
  unsigned int port;
  double start,elapsed;
  pid_t server = start_server (serve,&port);

  check (server > 0,connection,"the server starts");
  if (server <= 0) return;
  snprintf (name,sizeof (name),"{127.0.0.1:%u/imap%s}",port,flags);
  mail_valid_net_parse (name,&mailbox);
  stream = net_open (&mailbox,NIL,0,
		     (NETDRIVER *) mail_parameters (NIL,GET_SSLDRIVER,NIL),
		     "imaps",0);
  check (stream != NIL,connection,"it opens");
  if (stream) {
    line = net_getline (stream);
    check (line && !strcmp (line,"ready"),connection,"it reads a line");
    if (line) fs_give ((void **) &line);
    net_soutr (stream,"hello\r\n");
    line = net_getline (stream);
    check (line && !strcmp (line,"hello"),connection,"it sends a line");
    if (line) fs_give ((void **) &line);
    net_soutr (stream,"12345");
    check (net_getbuffer (stream,5,buffer) && !strcmp (buffer,"12345"),
	   connection,"it reads a buffer");
    send_alarm_every (300);
    start = monotonic_seconds ();
    line = net_getline (stream);
    elapsed = monotonic_seconds () - start;
    send_alarm_every (0);
    check (!line && elapsed > 0.99 && elapsed < 1.9,connection,
	   "a silent server times out after 1 second, despite signals");
    net_close (stream);
  }
  kill (server,SIGKILL);
  waitpid (server,NULL,0);
}

int main (void)
{
  struct rlimit file_limit;

#include "linkage.c"

  getrlimit (RLIMIT_NOFILE,&file_limit);
  if (file_limit.rlim_cur < FD_SETSIZE + 16) {
    file_limit.rlim_cur = FD_SETSIZE + 16;
    if (setrlimit (RLIMIT_NOFILE,&file_limit)) return SKIPPED;
  }
  if (!open_files_past_select_limit ()) return SKIPPED;

  mail_parameters (NIL,SET_OPENTIMEOUT,(void *) 5L);
  mail_parameters (NIL,SET_READTIMEOUT,(void *) 1L);
  check_connection ("plain connection","/notls",echo);
#ifdef WITH_TLS
  check_connection ("TLS connection","/ssl/novalidate-cert",echo_tls);
#endif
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
