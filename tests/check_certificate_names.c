#include <openssl/pem.h>
#include <openssl/rsa.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>
#include <arpa/inet.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#include "c-client.h"

#define HOST "mail.example.com"
#define MISMATCH "Server name does not match certificate"

enum { ACCEPTED,REJECTED,WRONG_ERROR };

typedef struct {
  const char *description;
  char *host;
  const char *organization;
  const char *common_name;
  const char *alternative_names;
  int expected_result;
} NAME_TEST;

/* A '!' in a certificate name stands for a zero byte. */
static const NAME_TEST name_tests[] = {
  {"same alternative name",HOST,0,"x","DNS:other.test,DNS:" HOST,ACCEPTED},
  {"same alternative name in capitals",HOST,0,"x","DNS:MAIL.Example.COM",
   ACCEPTED},
  {"same alternative name, empty subject",HOST,0,0,"DNS:" HOST,ACCEPTED},
  {"same alternative name after other types",HOST,0,"x",
   "otherName:1.2.3.4;UTF8:x,RID:1.2.840.113549,email:a@b.test,DNS:" HOST,
   ACCEPTED},
  {"same common name",HOST,0,HOST,0,ACCEPTED},
  {"same common name after an organization",HOST,"Example",HOST,0,ACCEPTED},
  {"wildcard for the first label",HOST,0,"x","DNS:*.example.com",ACCEPTED},
  {"same IPv4 address","127.0.0.1",0,"x","IP:127.0.0.1",ACCEPTED},
  {"same IPv4 address in brackets","[127.0.0.1]",0,"x","IP:127.0.0.1",
   ACCEPTED},
  {"same IPv6 address in brackets","[::1]",0,"x","IP:::1",ACCEPTED},
  {"short form of the same IPv4 address","[127.1]",0,"x","IP:127.0.0.1",
   ACCEPTED},
  {"address as common name","127.0.0.1",0,"127.0.0.1",0,ACCEPTED},

  {"other names",HOST,0,"other.test","DNS:other.test",REJECTED},
  {"other IPv4 address","[127.0.0.1]",0,"x","IP:127.0.0.2",REJECTED},
  {"octal form of another IPv4 address","[010.0.0.1]",0,"x","IP:10.0.0.1",
   REJECTED},
  {"IPv4 broadcast address for a host name",HOST,0,"x","IP:255.255.255.255",
   REJECTED},
  {"common name next to another IPv4 address","[127.0.0.1]",0,"127.0.0.1",
   "IP:127.0.0.2",REJECTED},
  {"subdomain of a host with a leading dot",".example.com",0,"x","DNS:" HOST,
   REJECTED},
  {"common name next to another alternative name",HOST,0,HOST,
   "DNS:other.test",REJECTED},
  {"e-mail address",HOST,0,"x","email:" HOST,REJECTED},
  {"URI",HOST,0,"x","URI:" HOST,REJECTED},
  {"16 bytes of an IPv6 address",HOST,0,"x",
   "IP:6d61:696c:2e65:7861:6d70:6c65:2e63:6f6d",REJECTED},
  {"registered ID",HOST,0,"x","RID:1.2.840.113549",REJECTED},
  {"zero byte in an alternative name",HOST,0,"x","DNS:" HOST "!.other.test",
   REJECTED},
  {"zero byte in the common name",HOST,0,HOST "!.other.test",0,REJECTED},
  {"organization",HOST,HOST,0,0,REJECTED},
  {"common name inside the organization",HOST,"x/CN=" HOST,0,0,REJECTED},
  {"wildcard for a top-level domain","example.com",0,"x","DNS:*.com",REJECTED},
  {"wildcard for part of a label",HOST,0,"x","DNS:m*.example.com",REJECTED},
  {"wildcard in the second label",HOST,0,"x","DNS:mail.*.com",REJECTED},
  {"wildcards for two labels",HOST,0,"x","DNS:*.*.com",REJECTED},
  {"wildcard for a longer name","a.mail.example.com",0,"x","DNS:*.example.com",
   REJECTED},
};

static int failure_count = 0;
static char last_message[MAILTMPLEN];
static long query_answer = NIL;
static int query_count = 0;

static void check (int is_ok,const char *what)
{
  printf ("%s: %s\n",is_ok ? "ok" : "FAILED",what);
  if (!is_ok) failure_count++;
}

static EVP_PKEY *create_key (void)
{
  EVP_PKEY *key = NULL;
  EVP_PKEY_CTX *context = EVP_PKEY_CTX_new_id (EVP_PKEY_RSA,NULL);
  EVP_PKEY_keygen_init (context);
  EVP_PKEY_CTX_set_rsa_keygen_bits (context,2048);
  EVP_PKEY_keygen (context,&key);
  EVP_PKEY_CTX_free (context);
  return key;
}

static void add_subject_entry (X509_NAME *subject,int nid,const char *text)
{
  char value[MAILTMPLEN],*zero_byte;
  int length = text ? strlen (text) : 0;
  if (!text) return;
  strcpy (value,text);
  if ((zero_byte = strchr (value,'!')) != NULL) *zero_byte = '\0';
  X509_NAME_add_entry_by_NID (subject,nid,V_ASN1_UTF8STRING,
			      (unsigned char *) value,length,-1,0);
}

static void add_extension (X509 *cert,int nid,const char *value)
{
  X509V3_CTX context;
  X509_EXTENSION *extension;
  ASN1_OCTET_STRING *data;
  unsigned char *zero_byte;
  X509V3_set_ctx_test (&context);
  extension = X509V3_EXT_conf_nid (NULL,&context,nid,(char *) value);
  data = (ASN1_OCTET_STRING *) X509_EXTENSION_get_data (extension);
  zero_byte = (unsigned char *) memchr (ASN1_STRING_get0_data (data),'!',
					ASN1_STRING_length (data));
  if (zero_byte) *zero_byte = '\0';
  X509_add_ext (cert,extension,-1);
  X509_EXTENSION_free (extension);
}

static X509 *create_certificate (EVP_PKEY *key,const char *organization,
				 const char *common_name,
				 const char *alternative_names)
{
  static long serial = 1;
  X509 *cert = X509_new ();
  X509_NAME *subject = X509_NAME_new ();
  X509_NAME *issuer = X509_NAME_new ();
  int is_authority = (serial == 1);
  add_subject_entry (subject,NID_organizationName,organization);
  add_subject_entry (subject,NID_commonName,common_name);
  add_subject_entry (issuer,NID_commonName,"Test authority");
  X509_set_version (cert,2);
  ASN1_INTEGER_set (X509_get_serialNumber (cert),serial++);
  X509_set_subject_name (cert,subject);
  X509_set_issuer_name (cert,issuer);
  X509_gmtime_adj (X509_getm_notBefore (cert),-3600);
  X509_gmtime_adj (X509_getm_notAfter (cert),3600);
  X509_set_pubkey (cert,key);
  if (is_authority)
    add_extension (cert,NID_basic_constraints,"critical,CA:TRUE");
  if (alternative_names)
    add_extension (cert,NID_subject_alt_name,alternative_names);
  X509_sign (cert,key,EVP_sha256 ());
  X509_NAME_free (subject);
  X509_NAME_free (issuer);
  return cert;
}

static long answer_certificate_query (char *reason,char *host,char *cert)
{
  if (!strcmp (reason,MISMATCH) && !strcmp (host,HOST)) query_count++;
  return query_answer;
}

static int connect_client (unsigned short port,char *host,unsigned long flags)
{
  sslstart_t start_tls = (sslstart_t) mail_parameters (NIL,GET_SSLSTART,NIL);
  NETDRIVER *tls_driver = (NETDRIVER *) mail_parameters (NIL,GET_SSLDRIVER,NIL);
  TCPSTREAM *tcp_stream = tcp_open ("[127.0.0.1]",NIL,port);
  void *tls_stream = tcp_stream ? (*start_tls) (tcp_stream,host,flags) : NIL;
  if (tls_stream) {
    (*tls_driver->close) (tls_stream);
    return ACCEPTED;
  }
  return (query_count || strstr (last_message,MISMATCH)) ?
    REJECTED : WRONG_ERROR;
}

static int connect_to_server (int listener,X509 *cert,EVP_PKEY *key,char *host,
			      unsigned long flags)
{
  struct sockaddr_in address;
  socklen_t address_length = sizeof (address);
  SSL_CTX *context;
  SSL *connection;
  int sock,status;
  char byte;
  pid_t client;
  getsockname (listener,(struct sockaddr *) &address,&address_length);
  fflush (stdout);
  if (!(client = fork ()))
    _exit (connect_client (ntohs (address.sin_port),host,flags));
  context = SSL_CTX_new (SSLv23_server_method ());
  SSL_CTX_use_certificate (context,cert);
  SSL_CTX_use_PrivateKey (context,key);
  connection = SSL_new (context);
  sock = accept (listener,NULL,NULL);
  SSL_set_fd (connection,sock);
  if (SSL_accept (connection) > 0) SSL_read (connection,&byte,1);
  SSL_free (connection);
  SSL_CTX_free (context);
  close (sock);
  waitpid (client,&status,0);
  return WIFEXITED (status) ? WEXITSTATUS (status) : -WTERMSIG (status);
}

int main (void)
{
  char authority_file[] = "test_authority_XXXXXX";
  struct sockaddr_in address;
  int listener = socket (AF_INET,SOCK_STREAM,0);
  EVP_PKEY *key = create_key ();
  X509 *authority = create_certificate (key,0,"Test authority",0);
  X509 *cert;
  FILE *file = fdopen (mkstemp (authority_file),"w");
  size_t i;

#include "linkage.c"

  signal (SIGPIPE,SIG_IGN);
  PEM_write_X509 (file,authority);
  fclose (file);
  setenv ("SSL_CERT_FILE",authority_file,1);
  memset (&address,0,sizeof (address));
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
  bind (listener,(struct sockaddr *) &address,sizeof (address));
  listen (listener,1);

  for (i = 0; i < sizeof (name_tests) / sizeof (name_tests[0]); i++) {
    const NAME_TEST *test = &name_tests[i];
    char description[MAILTMPLEN];
    int result;
    cert = create_certificate (key,test->organization,test->common_name,
			       test->alternative_names);
    result = connect_to_server (listener,cert,key,test->host,NIL);
    sprintf (description,"%s is %s (result %d)",test->description,
	     (test->expected_result == ACCEPTED) ? "accepted" : "rejected",
	     result);
    check (result == test->expected_result,description);
    X509_free (cert);
  }

  cert = create_certificate (key,0,"x","DNS:other.test");
  check (connect_to_server (listener,cert,key,HOST,NET_NOVALIDATECERT) ==
	 ACCEPTED,"/novalidate-cert accepts other names");
  mail_parameters (NIL,SET_SSLCERTIFICATEQUERY,
		   (void *) answer_certificate_query);
  check (connect_to_server (listener,cert,key,HOST,NIL) == REJECTED,
	 "the program can reject other names");
  query_answer = LONGT;
  check (connect_to_server (listener,cert,key,HOST,NIL) == ACCEPTED,
	 "the program can accept other names");
  X509_free (cert);

  unlink (authority_file);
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
void mm_log (char *string,long errflg)
{
  fprintf (stderr,"%s\n",string);
  sprintf (last_message,"%.1000s",string);
}
void mm_dlog (char *string) {}
void mm_login (NETMBX *mb,char *user,char **password,long trial) { *user = '\0'; }
void mm_critical (MAILSTREAM *stream) {}
void mm_nocritical (MAILSTREAM *stream) {}
long mm_diskerror (MAILSTREAM *stream,long errcode,long serious) { return NIL; }
void mm_fatal (char *string) { fprintf (stderr,"%s\n",string); }
