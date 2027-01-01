#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include "c-client.h"

#ifdef WITHOUT_MM_LOGIN_METHOD
#define HAS_OAUTH 0
#else
#define HAS_OAUTH 1
#endif

static int failure_count = 0;

static void check (int is_ok,const char *what)
{
  printf ("%s: %s\n",is_ok ? "ok" : "FAILED",what);
  if (!is_ok) failure_count++;
}

static long peak_memory (void)
{
  struct rusage usage;
  getrusage (RUSAGE_SELF,&usage);
  return usage.ru_maxrss;
}

static void parse_type_and_encoding (BODY *body,char *name)
{
  rfc822_parse_content_header (body,"TYPE",name);
  rfc822_parse_content_header (body,"TRANSFER-ENCODING",name);
}

static void check_full_tables (void)
{
  static char long_name[1000001];
  char short_name[20];
  long initial_peak_memory;
  BODY *body = mail_newbody ();
  int i;

  for (i = 0; i <= TYPEMAX; i++) {
    sprintf (short_name,"name-%d",i);
    parse_type_and_encoding (body,short_name);
  }
  check (body->type == TYPEOTHER && body->encoding == ENCOTHER,
	 "a new name is unknown when its table is full");

  memset (long_name,'x',sizeof (long_name) - 1);
  initial_peak_memory = peak_memory ();
  for (i = 0; i < 50; i++) parse_type_and_encoding (body,long_name);
#ifndef __SANITIZE_ADDRESS__
  check (peak_memory () < 2 * initial_peak_memory,
	 "a name that does not fit in its table is freed");
#endif
  mail_free_body (&body);
}

int main (int argc,char *argv[])
{
  MAILSTREAM *stream;
  NETMBX network_mailbox;
  ENVELOPE *envelope;
  BODY *font_body;
  char font_type[] = "font/woff";
  SIZEDTEXT subject,decoded_subject;
  char *body;
  unsigned long body_length = 0;

  if (argc != 2) {
    fprintf (stderr,"Usage: %s MAILBOX_FILE\n",argv[0]);
    return 2;
  }

#include "linkage.c"

  check (mail_lookup_auth_name ("PLAIN",NIL) != 0,"PLAIN login is available");
  check ((mail_lookup_auth_name ("XOAUTH2",NIL) != 0) == HAS_OAUTH,
	 "XOAUTH2 login needs mm_login_method");
  check ((mail_lookup_auth_name ("OAUTHBEARER",NIL) != 0) == HAS_OAUTH,
	 "OAUTHBEARER login needs mm_login_method");
  check ((mail_valid_net_parse ("{localhost/auth=XOAUTH2}INBOX",
				&network_mailbox) != NIL) == HAS_OAUTH,
	 "/auth=XOAUTH2 needs mm_login_method");
  check ((mail_valid_net_parse ("{localhost/auth=OAUTHBEARER}INBOX",
				&network_mailbox) != NIL) == HAS_OAUTH,
	 "/auth=OAUTHBEARER needs mm_login_method");
  check ((mail_valid_net_parse ("{graph.microsoft.com/graph}INBOX",
				&network_mailbox) != NIL) == HAS_OAUTH,
	 "/graph needs mm_login_method");
  check (mail_valid_net_parse ("{localhost/auth=PLAIN}INBOX",
			       &network_mailbox) != NIL,"/auth=PLAIN is accepted");

  check (TYPEOTHER == 8 && !strcmp (body_types[8],"X-UNKNOWN"),
	 "TYPEOTHER is 8, as in the 2007 version");
  font_body = mail_newbody ();
  rfc822_parse_content_header (font_body,"TYPE",font_type);
  check (font_body->type == 9 && !strcmp (body_types[9],"FONT"),
	 "a type that is not in the table gets the next number, 9");
  mail_free_body (&font_body);
  check_full_tables ();

  stream = mail_open (NIL,argv[1],OP_READONLY);
  check (stream != NIL,"the mailbox opens");
  if (!stream) return 1;
  check (!strcmp (stream->dtb->name,"unix"),"the mailbox is read as a Unix one");
  check (stream->nmsgs == 2,"it has two messages");

  envelope = mail_fetchenvelope (stream,1);
  check (envelope && envelope->subject &&
	 !strcmp (envelope->subject,"First message"),"the first subject is right");
  body = mail_fetchbody_full (stream,1,"1",&body_length,FT_PEEK);
  check (body && !strncmp (body,"Hello Bob.",10),"the first body is right");

  envelope = mail_fetchenvelope (stream,2);
  if (envelope && envelope->subject) {
    subject.data = (unsigned char *) envelope->subject;
    subject.size = strlen (envelope->subject);
    decoded_subject.data = NIL;
    utf8_mime2text (&subject,&decoded_subject,NIL);
    check (decoded_subject.size == 6 &&
	   !memcmp (decoded_subject.data,"Se\xc3\xb1" "al",6),
	   "the encoded second subject is decoded");
    if (decoded_subject.data != subject.data)
      fs_give ((void **) &decoded_subject.data);
  }
  else check (0,"the second message has a subject");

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
void mm_log (char *string,long errflg) { if (errflg != PARSE) fprintf (stderr,"%s\n",string); }
void mm_dlog (char *string) {}
void mm_login (NETMBX *mb,char *user,char *password,long trial) { *user = *password = '\0'; }
#ifndef WITHOUT_MM_LOGIN_METHOD
void mm_login_method (NETMBX *mb,char *user,void *login,long trial,
		      char *method) { *user = '\0'; }
#endif
void mm_critical (MAILSTREAM *stream) {}
void mm_nocritical (MAILSTREAM *stream) {}
long mm_diskerror (MAILSTREAM *stream,long errcode,long serious) { return NIL; }
void mm_fatal (char *string) { fprintf (stderr,"%s\n",string); }
