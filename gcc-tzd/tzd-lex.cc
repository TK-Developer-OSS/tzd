/* TzD lexer boundary (see tzd-lex.h).  */

#include "config.h"
#include "system.h"
#include "coretypes.h"
#include "options.h"
#include "cpplib.h"
#include "input.h"
#include "diagnostic-core.h"
#include "tzd-lex.h"

static struct obstack tzd_lex_obstack;
static bool tzd_lex_obstack_ready;

static const char *
save_text (const unsigned char *s)
{
  return (const char *) obstack_copy0 (&tzd_lex_obstack, s,
				       strlen ((const char *) s));
}

bool tzd_extensions_enabled;

/* Keywords of the C core shared by .c and .d.  */
static const char *const c_keywords[] = {
  "auto", "break", "case", "char", "const", "continue", "default", "do",
  "double", "else", "enum", "extern", "float", "for", "goto", "if",
  "inline", "int", "long", "register", "restrict", "return", "short",
  "signed", "sizeof", "static", "struct", "switch", "typedef", "union",
  "unsigned", "void", "volatile", "while", "_Bool", 0
};

/* Keywords that exist only in TzD (.d) mode.  */
static const char *const tzd_keywords[] = {
  "class", "extends", "abstract", "public", "private", "string",
  "bool", "true", "false", "null", 0
};

static bool
in_list (const char *const *list, const char *s)
{
  for (; *list; list++)
    if (strcmp (*list, s) == 0)
      return true;
  return false;
}

void
tzd_lex_init (const char *main_file)
{
  size_t n = main_file ? strlen (main_file) : 0;
  if (!tzd_lex_obstack_ready)
    {
      gcc_obstack_init (&tzd_lex_obstack);
      tzd_lex_obstack_ready = true;
    }
  tzd_extensions_enabled = n >= 2 && strcmp (main_file + n - 2, ".d") == 0;
}

/* Set by `#pragma tzd <feature>` (declared in tzd-lex.h, registered in
   tzd-opts.cc).  */
bool tzd_pragma_atomics;
bool tzd_pragma_returns_twice;
bool tzd_pragma_libd;
bool tzd_pragma_arg_block;
bool tzd_pragma_integer_in_pointer;
bool tzd_pragma_pointer_via_integer;

/* The TYPE.FIELD pairs of `#pragma tzd lazy_pointer` and of
   `#pragma tzd align_member` (with N).  */
#define TZD_LAZY_MAX 64
static const char *tzd_lazy_type[TZD_LAZY_MAX], *tzd_lazy_field[TZD_LAZY_MAX];
static int tzd_lazy_n;
static const char *tzd_al_type[TZD_LAZY_MAX], *tzd_al_field[TZD_LAZY_MAX];
static int tzd_al_n, tzd_al_bytes[TZD_LAZY_MAX];
static const char *tzd_wh_type[TZD_LAZY_MAX], *tzd_wh_field[TZD_LAZY_MAX];
static int tzd_wh_n;
#define TZD_HOLDS_MAX 8
static const char *tzd_fh_type[TZD_LAZY_MAX], *tzd_fh_field[TZD_LAZY_MAX];
static const char *tzd_fh_list[TZD_LAZY_MAX][TZD_HOLDS_MAX + 1];
static int tzd_fh_n;

bool
tzd_fnptr_holds_any (void)
{
  return tzd_fh_n > 0;
}

const char *const *
tzd_fnptr_holds (const char *type, const char *field)
{
  for (int i = 0; i < tzd_fh_n; i++)
    if (strcmp (tzd_fh_type[i], type) == 0
	&& strcmp (tzd_fh_field[i], field) == 0)
      return tzd_fh_list[i];
  return NULL;
}

/* `#pragma tzd managed_override NAME...`.  */
#define TZD_MO_MAX 16
static char *tzd_mo[TZD_MO_MAX];
static int tzd_mo_n;

bool
tzd_managed_override_p (const char *name)
{
  for (int i = 0; i < tzd_mo_n; i++)
    if (strcmp (tzd_mo[i], name) == 0)
      return true;
  return false;
}

static void
managed_override_pragma (cpp_reader *pfile, location_t loc)
{
  int k = 0;
  for (const cpp_token *t = cpp_get_token (pfile);
       t->type != CPP_PRAGMA_EOL && t->type != CPP_EOF;
       t = cpp_get_token (pfile))
    if (t->type != CPP_NAME || tzd_mo_n == TZD_MO_MAX)
      {
	error_at (loc, "%<#pragma tzd managed_override%> takes up to %d "
		  "function names", TZD_MO_MAX);
	k = -1;
      }
    else if (k >= 0)
      {
	tzd_mo[tzd_mo_n++]
	  = xstrdup ((const char *) cpp_token_as_text (pfile, t));
	k++;
      }
  if (k == 0)
    error_at (loc, "%<#pragma tzd managed_override%> takes function names");
}

/* `#pragma tzd refuse_call FUNCTION N`.  */
#define TZD_RC_MAX 16
static char *tzd_rc_name[TZD_RC_MAX];
static long tzd_rc_val[TZD_RC_MAX];
static int tzd_rc_n;

bool
tzd_refuse_call_p (const char *function, long *value)
{
  for (int i = 0; i < tzd_rc_n; i++)
    if (strcmp (tzd_rc_name[i], function) == 0)
      {
	*value = tzd_rc_val[i];
	return true;
      }
  return false;
}

static void
refuse_call_pragma (cpp_reader *pfile, location_t loc)
{
  const cpp_token *a = cpp_get_token (pfile);
  const cpp_token *b = a->type == CPP_NAME ? cpp_get_token (pfile) : a;
  const cpp_token *e = b->type == CPP_NUMBER ? cpp_get_token (pfile) : b;
  if (a->type != CPP_NAME || b->type != CPP_NUMBER
      || e->type != CPP_PRAGMA_EOL || tzd_rc_n == TZD_RC_MAX)
    {
      error_at (loc, "%<#pragma tzd refuse_call%> takes a function name and "
		"an integer");
      for (; e->type != CPP_PRAGMA_EOL && e->type != CPP_EOF;
	   e = cpp_get_token (pfile))
	;
      return;
    }
  tzd_rc_name[tzd_rc_n] = xstrdup ((const char *) cpp_token_as_text (pfile, a));
  tzd_rc_val[tzd_rc_n++]
    = strtol ((const char *) cpp_token_as_text (pfile, b), NULL, 0);
}

/* `#pragma tzd stack_reader FUNCTION...`.  */
#define TZD_SR_MAX 32
static char *tzd_sr[TZD_SR_MAX];
static int tzd_sr_n;

bool
tzd_stack_reader_p (const char *function)
{
  for (int i = 0; i < tzd_sr_n; i++)
    if (strcmp (tzd_sr[i], function) == 0)
      return true;
  return false;
}

static void
stack_reader_pragma (cpp_reader *pfile, location_t loc)
{
  int k = 0;
  for (const cpp_token *t = cpp_get_token (pfile);
       t->type != CPP_PRAGMA_EOL && t->type != CPP_EOF;
       t = cpp_get_token (pfile))
    if (t->type != CPP_NAME || tzd_sr_n == TZD_SR_MAX)
      {
	error_at (loc, "%<#pragma tzd stack_reader%> takes up to %d function "
		  "names", TZD_SR_MAX);
	k = -1;
      }
    else if (k >= 0)
      {
	const char *n = (const char *) cpp_token_as_text (pfile, t);
	if (!tzd_stack_reader_p (n))
	  tzd_sr[tzd_sr_n++] = xstrdup (n);
	k++;
      }
  if (k == 0)
    error_at (loc, "%<#pragma tzd stack_reader%> takes function names");
}

/* The rest of `#pragma tzd fnptr_holds`: NAME . NAME NAME..., the end.  */
static void
fnptr_holds_pragma (cpp_reader *pfile, location_t loc)
{
  const cpp_token *a = cpp_get_token (pfile);
  const cpp_token *dot = a->type == CPP_NAME ? cpp_get_token (pfile) : a;
  const cpp_token *b = dot->type == CPP_DOT ? cpp_get_token (pfile) : dot;
  bool ok = a->type == CPP_NAME && dot->type == CPP_DOT && b->type == CPP_NAME
	    && tzd_fh_n < TZD_LAZY_MAX;
  int k = 0;
  const cpp_token *t = b->type == CPP_NAME ? cpp_get_token (pfile) : b;
  if (ok)
    {
      tzd_fh_type[tzd_fh_n] = xstrdup ((const char *) cpp_token_as_text (pfile, a));
      tzd_fh_field[tzd_fh_n] = xstrdup ((const char *) cpp_token_as_text (pfile, b));
    }
  for (; t->type != CPP_PRAGMA_EOL && t->type != CPP_EOF; t = cpp_get_token (pfile))
    {
      if (t->type != CPP_NAME || k == TZD_HOLDS_MAX)
	ok = false;
      else if (ok)
	tzd_fh_list[tzd_fh_n][k++] = xstrdup ((const char *) cpp_token_as_text (pfile, t));
    }
  if (!ok || k == 0)
    {
      error_at (loc, "%<#pragma tzd fnptr_holds%> takes TYPE.FIELD and 1 to %d "
		"type names", TZD_HOLDS_MAX);
      return;
    }
  tzd_fh_list[tzd_fh_n][k] = NULL;
  tzd_fh_n++;
}

int
tzd_align_member (const char *type, const char *field)
{
  for (int i = 0; i < tzd_al_n; i++)
    if (strcmp (tzd_al_type[i], type) == 0
	&& strcmp (tzd_al_field[i], field) == 0)
      return tzd_al_bytes[i];
  return 0;
}

bool
tzd_lazy_pointer_p (const char *type, const char *field)
{
  for (int i = 0; i < tzd_lazy_n; i++)
    if (strcmp (tzd_lazy_type[i], type) == 0
	&& strcmp (tzd_lazy_field[i], field) == 0)
      return true;
  return false;
}

#define TZD_REACH_MAX 256
static const char *tzd_mr_type[TZD_REACH_MAX], *tzd_mr_field[TZD_REACH_MAX];
static const char *tzd_mr_spec[TZD_REACH_MAX];
static int tzd_mr_n;

/* Entry I of the table (for the paths, which the parser resolves when
   it sees their root); false past the end.  */
bool
tzd_member_reach_entry (int i, const char **type, const char **field,
			const char **spec)
{
  if (i >= tzd_mr_n)
    return false;
  *type = tzd_mr_type[i];
  *field = tzd_mr_field[i];
  *spec = tzd_mr_spec[i];
  return true;
}

const char *
tzd_member_reach (const char *type, const char *field)
{
  for (int i = 0; i < tzd_mr_n; i++)
    if (strcmp (tzd_mr_type[i], type) == 0
	&& strcmp (tzd_mr_field[i], field) == 0)
      return tzd_mr_spec[i];
  return NULL;
}

/* Groups (task #79, #116, #120, #121): one list of writers and one of
   onetime names per group name in a unit, for the variables and the
   members that name the group alike.  The lists hold names, not
   functions: a function has its own function name and the group names
   given to it (tzd_fn_tags).  The first annotation of group G fixes the
   lists: WRITERS and ONETIME ("G1,G2"), or NULL for none.  A later one
   gives the same lists or leaves them out.  Sets *W and *O to the
   group's lists; false after an error.  */
#define TZD_GROUP_MAX 256
static const char *tzd_grp_name[TZD_GROUP_MAX], *tzd_grp_writers[TZD_GROUP_MAX],
		  *tzd_grp_onetime[TZD_GROUP_MAX];
static int tzd_grp_n;

/* A name: letters, digits, '_' and '-'.  */
static bool
name_char_p (int c)
{
  return ISALNUM (c) || c == '_' || c == '-';
}

/* LIST is names separated by ','.  */
static bool
name_list_p (const char *list)
{
  for (const char *q = list; *q; q++)
    if (!name_char_p (*q)
	&& !(*q == ',' && q != list && q[1] && q[1] != ','))
      return false;
  return *list != 0;
}

bool
tzd_group_lists (const char *g, const char *writers, const char *onetime,
		 location_t loc, const char **w, const char **o)
{
  *w = *o = NULL;
  if (!name_list_p (g) || strchr (g, ','))
    {
      error_at (loc, "group name %qs: letters, digits, %<_%> and %<-%> "
		"only", g);
      return false;
    }
  if ((writers && !name_list_p (writers))
      || (onetime && !name_list_p (onetime)))
    {
      error_at (loc, "%qs: names (letters, digits, %<_%>, %<-%>) "
		"separated by %<,%>", writers && !name_list_p (writers)
		? writers : onetime);
      return false;
    }
  for (int i = 0; i < tzd_grp_n; i++)
    if (strcmp (tzd_grp_name[i], g) == 0)
      {
	const char *hw = tzd_grp_writers[i], *ho = tzd_grp_onetime[i];
	if ((writers && (!hw || strcmp (writers, hw) != 0))
	    || (onetime && (!ho || strcmp (onetime, ho) != 0)))
	  {
	    error_at (loc, "group %qs was declared with writer=%s "
		      "onetime=%s: a later annotation of the group gives "
		      "the same lists or leaves them out", g,
		      hw ? hw : "(none)", ho ? ho : "(none)");
	    return false;
	  }
	*w = hw;
	*o = ho;
	return true;
      }
  if (tzd_grp_n == TZD_GROUP_MAX)
    {
      error_at (loc, "too many groups in one unit");
      return false;
    }
  tzd_grp_name[tzd_grp_n] = xstrdup (g);
  tzd_grp_writers[tzd_grp_n] = writers ? xstrdup (writers) : NULL;
  tzd_grp_onetime[tzd_grp_n] = onetime ? xstrdup (onetime) : NULL;
  *w = tzd_grp_writers[tzd_grp_n];
  *o = tzd_grp_onetime[tzd_grp_n];
  tzd_grp_n++;
  return true;
}

/* An annotation with writer= or onetime= was read (the whole unit is
   read before it is parsed): enter its group now, so that a function is
   known to be named by a group when its definition is parsed, wherever
   the annotation stands.  The annotation itself is applied, and its
   mistakes reported, when the parser reaches it (tzd_group_lists).  */
static void
group_prelist (const char *g, const char *writers, const char *onetime)
{
  if (!name_list_p (g) || strchr (g, ',')
      || (writers && !name_list_p (writers))
      || (onetime && !name_list_p (onetime))
      || tzd_grp_n == TZD_GROUP_MAX)
    return;
  for (int i = 0; i < tzd_grp_n; i++)
    if (strcmp (tzd_grp_name[i], g) == 0)
      return;
  tzd_grp_name[tzd_grp_n] = xstrdup (g);
  tzd_grp_writers[tzd_grp_n] = writers ? xstrdup (writers) : NULL;
  tzd_grp_onetime[tzd_grp_n] = onetime ? xstrdup (onetime) : NULL;
  tzd_grp_n++;
}

/* Group I of the unit (its name and lists, NULL for none); false past
   the end.  */
bool
tzd_group_entry (int i, const char **name, const char **writers,
		 const char **onetime)
{
  if (i >= tzd_grp_n)
    return false;
  *name = tzd_grp_name[i];
  *writers = tzd_grp_writers[i];
  *onetime = tzd_grp_onetime[i];
  return true;
}

/* The lists of group G, when the unit has declared it.  */
bool
tzd_group_find (const char *g, const char **writers, const char **onetime)
{
  for (int i = 0; i < tzd_grp_n; i++)
    if (strcmp (tzd_grp_name[i], g) == 0)
      {
	*writers = tzd_grp_writers[i];
	*onetime = tzd_grp_onetime[i];
	return true;
      }
  return false;
}

/* Is NAME one of the names in LIST ("G1,G2", or NULL)?  */
bool
tzd_name_in_list_p (const char *list, const char *name)
{
  size_t n = strlen (name);
  for (const char *s = list; s && *s; )
    {
      size_t k = strcspn (s, ",");
      if (k == n && memcmp (s, name, n) == 0)
	return true;
      s += k;
      if (*s == ',')
	s++;
    }
  return false;
}

/* Does a list of a group declared so far in the unit hold NAME?  */
bool
tzd_name_listed_p (const char *name)
{
  for (int i = 0; i < tzd_grp_n; i++)
    if (tzd_name_in_list_p (tzd_grp_writers[i], name)
	|| tzd_name_in_list_p (tzd_grp_onetime[i], name))
      return true;
  return false;
}

/* Group names given to functions: `// @tzd group=G1,G2` right before a
   function, or `// @tzd function=F group=G1,G2` anywhere before F is
   defined (for sources compiled as they are).  A function with a group
   name N is what the name N stands for in a writer= or onetime= list,
   and a writer of group N itself.  */
#define TZD_FNTAG_MAX 4096
static const char *tzd_ft_fn[TZD_FNTAG_MAX], *tzd_ft_names[TZD_FNTAG_MAX];
static int tzd_ft_n;

bool
tzd_fn_tag_add (const char *fn, const char *names, location_t loc)
{
  if (!name_list_p (names))
    {
      error_at (loc, "%qs: group names (letters, digits, %<_%>, %<-%>) "
		"separated by %<,%>", names);
      return false;
    }
  for (int i = 0; i < tzd_ft_n; i++)
    if (strcmp (tzd_ft_fn[i], fn) == 0)
      {
	tzd_ft_names[i] = concat (tzd_ft_names[i], ",", names, NULL);
	return true;
      }
  if (tzd_ft_n == TZD_FNTAG_MAX)
    {
      error_at (loc, "too many functions with group names in one unit");
      return false;
    }
  tzd_ft_fn[tzd_ft_n] = xstrdup (fn);
  tzd_ft_names[tzd_ft_n++] = xstrdup (names);
  return true;
}

/* The group names given to function FN ("G1,G2"), or NULL.  */
const char *
tzd_fn_tags (const char *fn)
{
  for (int i = 0; i < tzd_ft_n; i++)
    if (strcmp (tzd_ft_fn[i], fn) == 0)
      return tzd_ft_names[i];
  return NULL;
}

/* Is NAME a group name given to a function of the unit?  */
bool
tzd_given_name_p (const char *name)
{
  for (int i = 0; i < tzd_ft_n; i++)
    if (tzd_name_in_list_p (tzd_ft_names[i], name))
      return true;
  return false;
}

/* `// @tzd function=F group=G1,G2`.  */
static void
function_annot (tzd_annot *a)
{
  const char *f = NULL, *g = NULL;
  bool bad = false;
  for (unsigned i = 0; i < a->n; i++)
    {
      const char **slot = (strcmp (a->key[i], "function") == 0 ? &f
			   : strcmp (a->key[i], "group") == 0 ? &g : NULL);
      if (!slot || *slot || !a->val[i])
	bad = true;
      else
	*slot = a->val[i];
    }
  if (!bad && f)
    for (const char *q = f; *q; q++)
      if (!ISALNUM (*q) && *q != '_')
	bad = true;
  if (bad || !f || !g)
    {
      error_at (a->loc, "a %<@tzd function=%> annotation is %<function=F "
		"group=G1,G2%> (task #120)");
      return;
    }
  tzd_fn_tag_add (f, g, a->loc);
}

/* `// @tzd unit=groups` (kernel mode, task #139): this unit carries the
   lists of the groups for the whole kernel (sections tzd_gl, tzd_grps,
   tzd_mem); the other units name their functions only.  A list changes
   in one place, and the other units stay as they were compiled.  */
bool tzd_groups_unit;

/* `// @tzd memory=NAME group=G writer=G1,G2 onetime=G3` (kernel mode,
   task #140): the memory that the kernel runtime knows as NAME (kc2d:
   "pagecache", the pages that hold the contents of files) belongs to
   group G.  A store into it by a function that does not hold G stops
   the kernel.  */
#define TZD_MEM_MAX 64
static char *tzd_mem_name[TZD_MEM_MAX];
static char *tzd_mem_group[TZD_MEM_MAX];
static char *tzd_mem_fields[TZD_MEM_MAX];
static location_t tzd_mem_loc[TZD_MEM_MAX];
static int tzd_mem_n;

bool
tzd_memory_entry (int i, const char **name, const char **group,
		  const char **fields, location_t *loc)
{
  if (i < 0 || i >= tzd_mem_n)
    return false;
  *name = tzd_mem_name[i];
  *group = tzd_mem_group[i];
  *fields = tzd_mem_fields[i];
  *loc = tzd_mem_loc[i];
  return true;
}

/* TYPE.PATH or TYPE.PATH..LAST, names of letters, digits and '_'; PATH
   is a member, or members that are structs down to a member (a.b.c).  */
static bool
fields_spec_p (const char *f)
{
  int part = 0;		/* 0 the type, 1 the path, 2 the last member */
  bool in_name = false;
  for (const char *q = f; *q; q++)
    if (ISALNUM (*q) || *q == '_')
      in_name = true;
    else if (*q == '.' && q[1] == '.' && in_name && part == 1)
      part = 2, in_name = false, q++;
    else if (*q == '.' && in_name && part <= 1)
      part = 1, in_name = false;
    else
      return false;
  return in_name && part >= 1;
}

static void
memory_annot (tzd_annot *a)
{
  const char *m = NULL, *g = NULL, *w = NULL, *o = NULL, *f = NULL;
  bool bad = false;
  for (unsigned i = 0; i < a->n; i++)
    {
      const char **slot = (strcmp (a->key[i], "memory") == 0 ? &m
			   : strcmp (a->key[i], "fields") == 0 ? &f
			   : strcmp (a->key[i], "group") == 0 ? &g
			   : strcmp (a->key[i], "writer") == 0 ? &w
			   : strcmp (a->key[i], "onetime") == 0 ? &o : NULL);
      if (!slot || *slot || !a->val[i])
	bad = true;
      else
	*slot = a->val[i];
    }
  if (!bad && m)
    for (const char *q = m; *q; q++)
      if (!ISALNUM (*q) && *q != '_' && *q != ':' && *q != '-')
	bad = true;
  if (bad || !m || !*m || !g || (f && !fields_spec_p (f)))
    {
      error_at (a->loc, "a %<@tzd memory=%> annotation is %<memory=NAME "
		"group=G writer=G1,G2 onetime=G3%>, with %<fields=TYPE."
		"FIRST..LAST%> for a part of each object (task #140, #142)");
      return;
    }
  if (!flag_tzd_kernel)
    {
      error_at (a->loc, "%<@tzd memory=%> names memory of the kernel "
		"runtime: kernel mode only (task #140)");
      return;
    }
  if (!tzd_group_lists (g, w, o, a->loc, &w, &o))
    return;
  /* One part of a memory, one group: the same memory and fields again
     give the same group.  */
  for (int i = 0; i < tzd_mem_n; i++)
    if (strcmp (tzd_mem_name[i], m) == 0
	&& ((!f && !tzd_mem_fields[i])
	    || (f && tzd_mem_fields[i]
		&& strcmp (tzd_mem_fields[i], f) == 0)))
      {
	if (strcmp (tzd_mem_group[i], g) != 0)
	  error_at (a->loc, "memory %qs belongs to group %qs: one memory, "
		    "one group", m, tzd_mem_group[i]);
	return;
      }
  if (tzd_mem_n == TZD_MEM_MAX)
    {
      error_at (a->loc, "too many %<@tzd memory=%> annotations");
      return;
    }
  tzd_mem_name[tzd_mem_n] = xstrdup (m);
  tzd_mem_group[tzd_mem_n] = xstrdup (g);
  tzd_mem_fields[tzd_mem_n] = f ? xstrdup (f) : NULL;
  tzd_mem_loc[tzd_mem_n] = a->loc;
  tzd_mem_n++;
}

/* `// @tzd kept=TYPE.FIELD group=G` (kernel mode, task #144): a pointer
   to memory of group G is kept in member MEMBER of struct TYPE, a
   pointer with no type (void *).  The search for the writers of the
   group's memory (bin/tzd-flow) cannot follow a pointer through such a
   member; a place where it stops must be stated this way, or the
   search fails.  The statement changes no check: whoever takes the
   pointer from the member and stores through it is checked at run time
   like any other function.  */
#define TZD_KEPT_MAX 256
static char *tzd_kept_member[TZD_KEPT_MAX];
static char *tzd_kept_group[TZD_KEPT_MAX];
static location_t tzd_kept_loc[TZD_KEPT_MAX];
static int tzd_kept_n;

bool
tzd_kept_entry (int i, const char **member, const char **group,
		location_t *loc)
{
  if (i < 0 || i >= tzd_kept_n)
    return false;
  *member = tzd_kept_member[i];
  *group = tzd_kept_group[i];
  *loc = tzd_kept_loc[i];
  return true;
}

static void
kept_annot (tzd_annot *a)
{
  const char *k = NULL, *g = NULL;
  bool bad = false;
  for (unsigned i = 0; i < a->n; i++)
    {
      const char **slot = (strcmp (a->key[i], "kept") == 0 ? &k
			   : strcmp (a->key[i], "group") == 0 ? &g : NULL);
      if (!slot || *slot || !a->val[i])
	bad = true;
      else
	*slot = a->val[i];
    }
  if (bad || !k || !g || !fields_spec_p (k) || strstr (k, "..")
      || strchr (strchr (k, '.') + 1, '.')
      || !name_list_p (g) || strchr (g, ','))
    {
      error_at (a->loc, "a %<@tzd kept=%> annotation is %<kept=TYPE.FIELD "
		"group=G%> (task #144)");
      return;
    }
  if (!flag_tzd_kernel)
    {
      error_at (a->loc, "%<@tzd kept=%>: kernel mode only (task #144)");
      return;
    }
  bool known = false;
  for (int i = 0; i < tzd_grp_n; i++)
    if (strcmp (tzd_grp_name[i], g) == 0)
      known = true;
  if (!known)
    {
      error_at (a->loc, "%<kept=%s%>: no group %qs in this unit", k, g);
      return;
    }
  for (int i = 0; i < tzd_kept_n; i++)
    if (strcmp (tzd_kept_member[i], k) == 0
	&& strcmp (tzd_kept_group[i], g) == 0)
      return;
  if (tzd_kept_n == TZD_KEPT_MAX)
    {
      error_at (a->loc, "too many %<@tzd kept=%> annotations");
      return;
    }
  tzd_kept_member[tzd_kept_n] = xstrdup (k);
  tzd_kept_group[tzd_kept_n] = xstrdup (g);
  tzd_kept_loc[tzd_kept_n] = a->loc;
  tzd_kept_n++;
}

/* `// @tzd variable=NAME group=G writer=G1,G2 onetime=G3` (task #142):
   the annotation of a variable with static storage, written away from
   the variable's definition (for sources that are compiled as they
   are).  It applies to the definition at file scope of a variable
   named NAME in this unit; the keys and their meaning are those of the
   annotation right before the variable.  */
#define TZD_VAR_MAX 1024
static char *tzd_var_name[TZD_VAR_MAX];
static char *tzd_var_grp[TZD_VAR_MAX];
static location_t tzd_var_loc[TZD_VAR_MAX];
static int tzd_var_n;

bool
tzd_var_entry (int i, const char **name, const char **group)
{
  if (i < 0 || i >= tzd_var_n)
    return false;
  *name = tzd_var_name[i];
  *group = tzd_var_grp[i];
  return true;
}

const char *
tzd_var_group (const char *name, location_t *loc)
{
  for (int i = 0; i < tzd_var_n; i++)
    if (strcmp (tzd_var_name[i], name) == 0)
      {
	if (loc)
	  *loc = tzd_var_loc[i];
	return tzd_var_grp[i];
      }
  return NULL;
}

static void
variable_annot (tzd_annot *a)
{
  const char *v = NULL, *g = NULL, *w = NULL, *o = NULL;
  bool bad = false;
  for (unsigned i = 0; i < a->n; i++)
    {
      const char **slot = (strcmp (a->key[i], "variable") == 0 ? &v
			   : strcmp (a->key[i], "group") == 0 ? &g
			   : strcmp (a->key[i], "writer") == 0 ? &w
			   : strcmp (a->key[i], "onetime") == 0 ? &o : NULL);
      if (!slot || *slot || !a->val[i])
	bad = true;
      else
	*slot = a->val[i];
    }
  if (!bad && v)
    for (const char *q = v; *q; q++)
      if (!ISALNUM (*q) && *q != '_')
	bad = true;
  if (bad || !v || !*v || !g)
    {
      error_at (a->loc, "a %<@tzd variable=%> annotation is %<variable=NAME "
		"group=G writer=G1,G2 onetime=G3%> (task #142)");
      return;
    }
  if (!tzd_group_lists (g, w, o, a->loc, &w, &o))
    return;
  for (int i = 0; i < tzd_var_n; i++)
    if (strcmp (tzd_var_name[i], v) == 0)
      {
	if (strcmp (tzd_var_grp[i], g) != 0)
	  error_at (a->loc, "variable %qs belongs to group %qs: one "
		    "variable, one group", v, tzd_var_grp[i]);
	return;
      }
  if (tzd_var_n == TZD_VAR_MAX)
    {
      error_at (a->loc, "too many %<@tzd variable=%> annotations");
      return;
    }
  tzd_var_name[tzd_var_n] = xstrdup (v);
  tzd_var_grp[tzd_var_n] = xstrdup (g);
  tzd_var_loc[tzd_var_n] = a->loc;
  tzd_var_n++;
}

/* `// @tzd member=TYPE.FIELD group=G writer=G1,G2 reach=LIMIT`: the
   annotation of a member, written away from the member's declaration
   (for sources that are compiled as they are).  The keys and their
   meaning are those of the annotation right before the member.  The
   table holds "LIMIT;G".  */
static void
member_annot (tzd_annot *a)
{
  const char *m = NULL, *g = NULL, *w = NULL, *o = NULL, *rc = NULL;
  bool bad = false;
  for (unsigned i = 0; i < a->n; i++)
    {
      const char **slot = (strcmp (a->key[i], "member") == 0 ? &m
			   : strcmp (a->key[i], "group") == 0 ? &g
			   : strcmp (a->key[i], "writer") == 0 ? &w
			   : strcmp (a->key[i], "onetime") == 0 ? &o
			   : strcmp (a->key[i], "reach") == 0 ? &rc : NULL);
      if (!slot || *slot || !a->val[i])
	bad = true;
      else
	*slot = a->val[i];
    }
  /* TYPE.FIELD, or a path through members of unnamed types,
     TYPE.FIELD.FIELD; the root is a type name, or FUNCTION:VARIABLE for
     a variable whose type has no name.  */
  const char *dot = m ? strchr (m, '.') : NULL;
  bool shape = dot && dot != m && dot[1];
  if (shape)
    {
      const char *colon = NULL;
      for (const char *q = m; *q && shape; q++)
	if (*q == '.')
	  shape = q[1] && q[1] != '.' && q[1] != ':';
	else if (*q == ':')
	  shape = !colon && q < dot && q != m && q[1] != '.', colon = q;
	else if (!ISALNUM (*q) && *q != '_')
	  shape = false;
    }
  if (bad || !g || !rc || !shape)
    {
      error_at (a->loc, "a %<@tzd member=%> annotation is %<member=TYPE."
		"FIELD group=G writer=G1,G2 onetime=G3 reach=LIMIT%>; the "
		"member may be a path through unnamed types, and the root "
		"%<FUNCTION:VARIABLE%> (task #116)");
      return;
    }
  if (!tzd_group_lists (g, w, o, a->loc, &w, &o))
    return;
  if (tzd_mr_n == TZD_REACH_MAX)
    {
      error_at (a->loc, "too many %<@tzd member=%> annotations");
      return;
    }
  tzd_mr_type[tzd_mr_n] = xstrndup (m, dot - m);
  tzd_mr_field[tzd_mr_n] = xstrdup (dot + 1);
  tzd_mr_spec[tzd_mr_n] = concat (rc, ";", g, NULL);
  tzd_mr_n++;
}

/* The rest of `#pragma tzd lazy_pointer` / `align_member`: NAME . NAME
   (and N for align_member), then the end.  */
static void
member_pragma (cpp_reader *pfile, location_t loc, bool align, bool whole)
{
  const char *what = align ? "align_member"
		     : whole ? "whole_member" : "lazy_pointer";
  const cpp_token *a = cpp_get_token (pfile);
  const cpp_token *dot = a->type == CPP_NAME ? cpp_get_token (pfile) : a;
  const cpp_token *b = dot->type == CPP_DOT ? cpp_get_token (pfile) : dot;
  const cpp_token *n = b->type == CPP_NAME && align ? cpp_get_token (pfile) : b;
  const cpp_token *e = (align ? n->type == CPP_NUMBER : b->type == CPP_NAME)
		       ? cpp_get_token (pfile) : n;
  int bytes = 0;
  if (align && n->type == CPP_NUMBER)
    bytes = atoi ((const char *) cpp_token_as_text (pfile, n));
  if (a->type != CPP_NAME || dot->type != CPP_DOT || b->type != CPP_NAME
      || e->type != CPP_PRAGMA_EOL
      || (align && (bytes < 1 || bytes > 64 || (bytes & (bytes - 1)))))
    {
      error_at (loc, "%<#pragma tzd %s%> takes TYPE.FIELD%s", what,
		align ? " N (a power of 2, at most 64)" : "");
      while (e->type != CPP_PRAGMA_EOL && e->type != CPP_EOF)
	e = cpp_get_token (pfile);
      return;
    }
  int &cnt = align ? tzd_al_n : whole ? tzd_wh_n : tzd_lazy_n;
  if (cnt == TZD_LAZY_MAX)
    {
      error_at (loc, "too many %<#pragma tzd %s%> directives", what);
      return;
    }
  const char *ta = xstrdup ((const char *) cpp_token_as_text (pfile, a));
  const char *fb = xstrdup ((const char *) cpp_token_as_text (pfile, b));
  if (align)
    {
      tzd_al_type[cnt] = ta;
      tzd_al_field[cnt] = fb;
      tzd_al_bytes[cnt] = bytes;
    }
  else if (whole)
    {
      tzd_wh_type[cnt] = ta;
      tzd_wh_field[cnt] = fb;
    }
  else
    {
      tzd_lazy_type[cnt] = ta;
      tzd_lazy_field[cnt] = fb;
    }
  cnt++;
}

/* ------------------------------------------------------------------ */
/* `// @tzd` annotations (task #79, spec 1).  libcpp calls tzd_lex_comment
   for every comment it lexes -- also in directives and in skipped #if
   blocks -- so an annotation is only taken when the source between its
   end and the next token the parser gets is blank (no directive, no
   other text): it then precedes that token directly.  The source is
   read in libcpp's buffer, only while that buffer is still the current
   one.  */

struct pending_annot {
  tzd_annot *a;
  cpp_buffer *buf;
  const char *file;
  int line;                    /* of the comment's end */
  const unsigned char *end;    /* just after the comment */
};
static vec<pending_annot> pending_annots;
static vec<tzd_annot *> all_annots;

/* Is the line holding TEXT (at column COL of line LINE) part of a
   preprocessor directive: its first non-blank character, or that of a
   line it continues with a backslash, is '#'?  */
static bool
directive_line_p (const unsigned char *text, int line, int col)
{
  const unsigned char *ls = text - (col - 1);
  for (;;)
    {
      for (const unsigned char *q = ls; q < text; q++)
	if (*q != ' ' && *q != '\t' && *q != '\f' && *q != '\v')
	  {
	    if (*q == '#')
	      return true;
	    break;
	  }
      /* Continued from the line before?  Only when that line is not the
	 first (its start is then after a newline we can find).  */
      if (line <= 2 || ls[-1] != '\n')
	return false;
      const unsigned char *pe = ls - 1;   /* the newline */
      if (pe[-1] == '\r')
	pe--;
      if (pe[-1] != '\\')
	return false;
      const unsigned char *q = pe - 1;
      while (q[-1] != '\n')
	q--;
      text = ls = q;
      line--;
      /* The whole previous line is checked from its start.  */
      for (const unsigned char *r = ls; r < pe - 1; r++)
	if (*r != ' ' && *r != '\t' && *r != '\f' && *r != '\v')
	  {
	    if (*r == '#')
	      return true;
	    break;
	  }
    }
}

void
tzd_lex_comment (cpp_reader *pfile, location_t loc, const unsigned char *text,
		 size_t len)
{
  if (len < 2 || text[0] != '/')
    return;
  bool block = text[1] == '*';
  const unsigned char *p = text + 2, *e = text + len;
  if (block && len >= 4)
    e -= 2;
  while (p < e && (*p == ' ' || *p == '\t'))
    p++;
  if (e - p < 4 || memcmp (p, "@tzd", 4) != 0
      || (p + 4 < e && !ISSPACE (p[4])))
    return;
  p += 4;
  expanded_location xl = expand_location (loc);
  if (!xl.file || xl.column <= 0)
    {
      error_at (loc, "%<@tzd%> annotation where its place cannot be told "
		"(task #79)");
      return;
    }
  if (directive_line_p (text, xl.line, xl.column))
    {
      error_at (loc, "%<@tzd%> annotation inside a preprocessor directive "
		"(task #79)");
      return;
    }
  if (!tzd_lex_obstack_ready)
    {
      gcc_obstack_init (&tzd_lex_obstack);
      tzd_lex_obstack_ready = true;
    }
  tzd_annot *a = XOBNEW (&tzd_lex_obstack, tzd_annot);
  memset (a, 0, sizeof *a);
  a->loc = loc;
  for (;;)
    {
      while (p < e && ISSPACE (*p))
	p++;
      if (p >= e)
	break;
      const unsigned char *ks = p;
      while (p < e && (ISALNUM (*p) || *p == '_'))
	p++;
      const unsigned char *ke = p;
      const unsigned char *vs = NULL, *ve = NULL;
      if (p < e && *p == '=')
	{
	  vs = ++p;
	  while (p < e && !ISSPACE (*p))
	    p++;
	  ve = p;
	}
      if (ks == ke || (vs && vs == ve) || (p < e && !ISSPACE (*p)))
	{
	  error_at (loc, "malformed %<@tzd%> annotation: write "
		    "%<key=value%> words (task #79)");
	  a->used = true;
	  return;
	}
      if (a->n == TZD_ANNOT_MAX)
	{
	  error_at (loc, "too many keys in one %<@tzd%> annotation");
	  a->used = true;
	  return;
	}
      a->key[a->n] = (const char *) obstack_copy0 (&tzd_lex_obstack, ks,
						   ke - ks);
      a->val[a->n] = vs ? (const char *) obstack_copy0 (&tzd_lex_obstack, vs,
							ve - vs) : NULL;
      a->n++;
    }
  if (a->n == 0)
    {
      error_at (loc, "empty %<@tzd%> annotation");
      return;
    }
  for (unsigned i = 0; i < a->n; i++)
    if (strcmp (a->key[i], "member") == 0
	|| strcmp (a->key[i], "function") == 0
	|| strcmp (a->key[i], "memory") == 0
	|| strcmp (a->key[i], "variable") == 0
	|| strcmp (a->key[i], "kept") == 0
	|| strcmp (a->key[i], "unit") == 0)
      {
	/* Names its target itself: applies here, to no declaration.  */
	a->used = true;
	if (strcmp (a->key[i], "member") == 0)
	  member_annot (a);
	else if (strcmp (a->key[i], "memory") == 0)
	  memory_annot (a);
	else if (strcmp (a->key[i], "variable") == 0)
	  variable_annot (a);
	else if (strcmp (a->key[i], "kept") == 0)
	  kept_annot (a);
	else if (strcmp (a->key[i], "unit") == 0)
	  {
	    if (a->n != 1 || !a->val[i] || strcmp (a->val[i], "groups") != 0
		|| !flag_tzd_kernel)
	      error_at (a->loc, "a %<@tzd unit=%> annotation is "
			"%<unit=groups%>, in kernel mode (task #139)");
	    else
	      tzd_groups_unit = true;
	  }
	else
	  function_annot (a);
	return;
      }
  {
    const char *g = NULL, *w = NULL, *o = NULL;
    for (unsigned i = 0; i < a->n; i++)
      if (strcmp (a->key[i], "group") == 0)
	g = a->val[i];
      else if (strcmp (a->key[i], "writer") == 0)
	w = a->val[i];
      else if (strcmp (a->key[i], "onetime") == 0)
	o = a->val[i];
    if (g && (w || o))
      group_prelist (g, w, o);
  }
  int end_line = xl.line;
  for (const unsigned char *q = text; q < text + len; q++)
    if (*q == '\n')
      end_line++;
  pending_annot pa = { a, cpp_get_buffer (pfile), xl.file, end_line,
		       text + len };
  pending_annots.safe_push (pa);
  all_annots.safe_push (a);
}

/* Attach the pending annotations to token T (at LOC) just produced.  */
static void
attach_annots (cpp_reader *pfile, const cpp_token *t, location_t loc,
	       struct tzd_token *tok)
{
  location_t xp = linemap_resolve_location (line_table, loc,
					    LRK_MACRO_EXPANSION_POINT, NULL);
  expanded_location tl = expand_location (xp);
  for (unsigned i = 0; i < pending_annots.length (); i++)
    {
      pending_annot &pa = pending_annots[i];
      bool ok = t->type != CPP_EOF && tl.file && tl.column > 0
		&& strcmp (tl.file, pa.file) == 0
		&& cpp_get_buffer (pfile) == pa.buf
		&& tl.line >= pa.line;
      if (ok)
	{
	  /* Blank up to the token: newlines, spaces and tabs only.  */
	  const unsigned char *q = pa.end;
	  int line = pa.line;
	  const unsigned char *ls = NULL;
	  while (ok)
	    {
	      if (line == tl.line)
		{
		  if (!ls)
		    {
		      /* Same line as the comment's end: the token's column
			 is after it.  */
		      ls = q;
		      while (ls[-1] != '\n' && line > 1)
			ls--;
		      if (line == 1)
			{
			  ok = false;
			  break;
			}
		    }
		  if (q >= ls + (tl.column - 1))
		    break;
		}
	      unsigned char c = *q;
	      if (c == '\n')
		{
		  line++;
		  ls = q + 1;
		}
	      else if (c != ' ' && c != '\t' && c != '\r' && c != '\f'
		       && c != '\v')
		ok = false;
	      q++;
	    }
	  ok = ok && q == ls + (tl.column - 1);
	}
      if (!ok)
	{
	  error_at (pa.a->loc, "a %<@tzd%> annotation must come right before "
		    "the declaration it applies to (task #79)");
	  pa.a->used = true;
	  continue;
	}
      if (tok->annot)
	{
	  error_at (pa.a->loc, "two %<@tzd%> annotations for one declaration: "
		    "write the keys in one");
	  pa.a->used = true;
	  continue;
	}
      tok->annot = pa.a;
    }
  pending_annots.truncate (0);
}

void
tzd_annot_check_unused (void)
{
  for (tzd_annot *a : all_annots)
    if (!a->used)
      error_at (a->loc, "this %<@tzd%> annotation applies to nothing "
		"(task #79)");
  all_annots.truncate (0);
}

void
tzd_lex_next (cpp_reader *pfile, struct tzd_token *tok)
{
  const cpp_token *t;
  location_t vloc = UNKNOWN_LOCATION;

  for (;;)
    {
      /* The virtual location: it remembers the macro expansion a token
	 came from, so the parser can tell user code that expands a system
	 header macro from the system header itself (native_region_p).  */
      t = cpp_get_token_with_location (pfile, &vloc);
      if (t->type == CPP_PADDING)
	continue;
      /* A deferred pragma.  `#pragma tzd <feature>` (registered in
	 tzd-opts.cc) sets a TzD directive by its id; any other pragma is
	 skipped to end of line as before (task #26/#61).  */
      if (t->type == CPP_PRAGMA)
	{
	  unsigned id = t->val.pragma;
	  if (id == TZD_PRAGMA_ATOMICS)
	    tzd_pragma_atomics = true;
	  else if (id == TZD_PRAGMA_RETURNS_TWICE)
	    tzd_pragma_returns_twice = true;
	  else if (id == TZD_PRAGMA_LIBD)
	    tzd_pragma_libd = true;
	  else if (id == TZD_PRAGMA_ARG_BLOCK)
	    tzd_pragma_arg_block = true;
	  else if (id == TZD_PRAGMA_INTEGER_IN_POINTER)
	    tzd_pragma_integer_in_pointer = true;
	  else if (id == TZD_PRAGMA_POINTER_VIA_INTEGER)
	    tzd_pragma_pointer_via_integer = true;
	  else if (id == TZD_PRAGMA_FNPTR_HOLDS)
	    {
	      fnptr_holds_pragma (pfile, t->src_loc);
	      continue;
	    }
	  else if (id == TZD_PRAGMA_STACK_READER)
	    {
	      stack_reader_pragma (pfile, t->src_loc);
	      continue;
	    }
	  else if (id == TZD_PRAGMA_REFUSE_CALL)
	    {
	      refuse_call_pragma (pfile, t->src_loc);
	      continue;
	    }
	  else if (id == TZD_PRAGMA_MANAGED_OVERRIDE)
	    {
	      managed_override_pragma (pfile, t->src_loc);
	      continue;
	    }
	  else if (id == TZD_PRAGMA_WHOLE_MEMBER
		   || id == TZD_PRAGMA_MEMBER_REACH)
	    error_at (t->src_loc, "%<#pragma tzd %s%> is gone: write the "
		      "annotation %<// @tzd member=TYPE.FIELD group=G "
		      "writer=G1,G2 reach=LIMIT%>",
		      id == TZD_PRAGMA_WHOLE_MEMBER ? "whole_member"
						    : "member_reach");
	  else if (id == TZD_PRAGMA_LAZY_POINTER
		   || id == TZD_PRAGMA_ALIGN_MEMBER)
	    {
	      member_pragma (pfile, t->src_loc, id == TZD_PRAGMA_ALIGN_MEMBER,
			     false);
	      continue;
	    }
	  do
	    t = cpp_get_token (pfile);
	  while (t->type != CPP_PRAGMA_EOL && t->type != CPP_EOF);
	  continue;
	}
      break;
    }

  tok->loc = vloc != UNKNOWN_LOCATION ? vloc : t->src_loc;
  tok->annot = NULL;
  if (pending_annots.length ())
    attach_annots (pfile, t, tok->loc, tok);
  tok->text = "";
  tok->str = NULL;
  tok->len = 0;
  tok->cval = 0;

  switch (t->type)
    {
    case CPP_EOF:
      tok->kind = TZD_EOF;
      return;
    case CPP_NAME:
      tok->text = save_text (cpp_token_as_text (pfile, t));
      tok->kind = (in_list (c_keywords, tok->text)
		   || (tzd_extensions_enabled
		       && in_list (tzd_keywords, tok->text)))
		  ? TZD_KEYWORD : TZD_IDENT;
      return;
    case CPP_NUMBER:
      tok->kind = TZD_NUMBER;
      break;
    case CPP_CHAR: case CPP_WCHAR: case CPP_CHAR16: case CPP_CHAR32:
    case CPP_UTF8CHAR:
      {
	unsigned int chars_seen;
	int unsignedp;
	cppchar_t v = cpp_interpret_charconst (pfile, t, &chars_seen,
					       &unsignedp);
	tok->kind = TZD_CHAR;
	/* Plain char literal: int whose value is the (signed) char.  */
	if (t->type == CPP_CHAR && chars_seen <= 1 && !unsignedp)
	  tok->cval = (signed char) v;
	else
	  tok->cval = (HOST_WIDE_INT) v;
      }
      break;
    case CPP_STRING: case CPP_WSTRING: case CPP_STRING16:
    case CPP_STRING32: case CPP_UTF8STRING:
      {
	cpp_string out;
	tok->kind = TZD_STRING;
	tok->strtype = t->type;
	tok->rawlen = t->val.str.len;
	tok->raw = (const unsigned char *) obstack_copy (&tzd_lex_obstack,
							 t->val.str.text,
							 t->val.str.len);
	if (t->type == CPP_STRING
	    && cpp_interpret_string (pfile, &t->val.str, 1, &out, CPP_STRING))
	  {
	    tok->len = out.len - 1;   /* drop the NUL */
	    tok->str = (const unsigned char *) obstack_copy (&tzd_lex_obstack,
							     out.text,
							     out.len);
	    free (CONST_CAST (unsigned char *, out.text));
	  }
	else
	  tok->str = (const unsigned char *) "";
      }
      break;
    default:
      tok->kind = TZD_PUNCT;
      break;
    }
  tok->text = save_text (cpp_token_as_text (pfile, t));
}

const char *
tzd_tk_name (enum tzd_tk kind)
{
  switch (kind)
    {
    case TZD_EOF: return "EOF";
    case TZD_IDENT: return "IDENT";
    case TZD_KEYWORD: return "KEYWORD";
    case TZD_NUMBER: return "NUMBER";
    case TZD_CHAR: return "CHAR";
    case TZD_STRING: return "STRING";
    case TZD_PUNCT: return "PUNCT";
    }
  return "?";
}

void
tzd_lex_dump (cpp_reader *pfile)
{
  struct tzd_token tok;

  do
    {
      tzd_lex_next (pfile, &tok);
      expanded_location xl = expand_location (tok.loc);
      printf ("%s:%d:%d %-7s %s\n", xl.file ? xl.file : "?", xl.line,
	      xl.column, tzd_tk_name (tok.kind), tok.text);
    }
  while (tok.kind != TZD_EOF);
}
