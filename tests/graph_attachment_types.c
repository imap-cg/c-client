/* The source itself: a message of Graph is a type of its own. */
#include "graph.c"

static int failure_count = 0;

static void check (int is_ok,const char *description)
{
  printf ("%s: %s\n",is_ok ? "ok" : "FAILED",description);
  if (!is_ok) failure_count++;
}

static int has_type (PART *part,const char *type,const char *subtype)
{
  char *name = part ? body_types[part->body.type] : NIL;
  return name && !strcmp (name,type) && part->body.subtype &&
    !strcmp (part->body.subtype,subtype);
}

static GRAPH_ATTACHMENT *attachment (char *media_type,int is_inline,
				     GRAPH_ATTACHMENT *next)
{
  GRAPH_ATTACHMENT *a = fs_get (sizeof (GRAPH_ATTACHMENT));
  memset (a,0,sizeof (GRAPH_ATTACHMENT));
  a->odata.mediaContentType = cpystr (media_type);
  a->contentType = cpystr (media_type);
  a->name = cpystr ("file");
  a->isInline = is_inline;
  a->next = next;
  return a;
}

/* Reads the structure of a message that has been downloaded already. */
static BODY *structure (MAILSTREAM *stream,GRAPH_ATTACHMENT *attachments)
{
  BODY *body = NIL;
  MESSAGECACHE *elt = mail_elt (stream,1);
  GRAPH_MESSAGE *msg = GDPQ;
  msg->attachments = attachments;
  mail_free_body (&elt->private.msg.body);
  graph_structure (stream,1,&body,NIL);
  return body;
}

int main (void)
{
  MAILSTREAM stream;
  GRAPHLOCAL local;
  GRAPH_MESSAGE *msg = graph_message_new ();
  GRAPH_ATTACHMENT *attachments;
  PART *part;
  BODY *body;
  int i;
  char media_type[20];

#include "linkage.c"

  memset (&stream,0,sizeof (stream));
  memset (&local,0,sizeof (local));
  stream.dtb = &graphdriver;
  stream.local = &local;
  (*(mailcache_t) mail_parameters (NIL,GET_CACHE,NIL)) (&stream,0,CH_INIT);
  mail_exists (&stream,1);
  msg->id = cpystr ("1");
  msg->body.contentType = cpystr ("text");
  msg->body.content = cpystr ("Hello\r\n");
  msg->valid = GPH_ATTACHMENTS | GPH_BODY | GPH_ALL_HEADERS | GPH_ENVELOPE;
  mail_elt (&stream,1)->private.driverp = msg;

  attachments =
    attachment ("font/woff",NIL,
		attachment ("image/png",NIL,
			    attachment ("Font/ttf",NIL,NIL)));
  body = structure (&stream,attachments);
  part = body ? body->nested.part->next : NIL;
  check (has_type (part,"FONT","WOFF"),"an unknown type gets its own name");
  part = part ? part->next : NIL;
  check (has_type (part,"IMAGE","PNG"),"a known type keeps its name");
  part = part ? part->next : NIL;
  check (has_type (part,"FONT","TTF"),"an unknown type is added once");

  body = structure (&stream,attachments);
  check (body && has_type (body->nested.part->next,"FONT","WOFF"),
	 "the type is the same when the structure is read again");

  body = structure (&stream,attachment ("chemical/x-pdb",T,NIL));
  check (body && has_type (body->nested.part->next,"CHEMICAL","X-PDB"),
	 "an unknown type of an inline attachment gets its own name");

  for (i = 0; i <= TYPEMAX; i++) {
    sprintf (media_type,"x-type%d/x",i);
    body = structure (&stream,attachment (media_type,NIL,NIL));
  }
  check (body && body->nested.part->next->body.type == TYPEOTHER,
	 "a type that does not fit in the table is TYPEOTHER");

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
