/* TzD late wipe pass (task #69, TK 2026-11-17).

   When optimizing, the parser leaves the destruction of automatic
   variables (all but volatile ones and variable-length arrays) to this
   pass, which runs after all the GIMPLE optimizations (inlining, scalar
   replacement): by then it is known which of them really live in memory
   and whose address is really taken.  This pass wipes

   - every automatic variable still referenced as memory that has no wipe
     yet (also the compiler's own aggregate temporaries, which the parser
     never saw), and
   - every parameter that is not a register value (an aggregate, such as
     a 24-byte managed pointer, arrives in the caller's argument area).

   Where: at the end of the variable's storage, which the gimplifier
   marked with a clobber at each exit of its scope -- so the variable is
   destroyed when its scope is left, as before, and variables of disjoint
   scopes still share stack bytes (wiping everything at the return made
   them all live there: bash's frames grew past its stack).  A forward
   data-flow pass then finds every variable that can reach a return
   without having been wiped on the way (no clobber: a parameter, an
   inlined parameter's copy, a temporary) and wipes it before that return.

   Then, in user programs, every return of every function is preceded by
   a call of libc2d's tzd_vregs_clear, which clears the whole vector state
   the CPU has (TK 2026-11-17: the safe side, whatever it costs; a lighter
   inline clear of xmm0-15 for functions that cannot run host code was
   tried and withdrawn).  The general registers are zeroed in the epilogue
   by -fzero-call-used-regs=all-gpr.

   The second pass in this file, tzdstack, destroys the stack memory a
   function leaves behind (see pass_tzd_stack).

   A variable that optimization kept in registers gets no stack home and
   no wipe: there is nothing in memory to destroy.  */

#define INCLUDE_STRING
#define INCLUDE_MAP
#define INCLUDE_SET
#define INCLUDE_VECTOR
#include "config.h"
#include "system.h"
#include "coretypes.h"
#include "backend.h"
#include "tree.h"
#include "gimple.h"
#include "tree-pass.h"
#include "ssa.h"
#include "gimple-iterator.h"
#include "gimple-walk.h"
#include "tree-dfa.h"
#include "fold-const.h"
#include "context.h"
#include "cfganal.h"
#include "bitmap.h"
#include "options.h"
#include "stor-layout.h"
#include "tzd-tree.h"
#include "tm.h"
#include "target.h"
#include "rtl.h"
#include "memmodel.h"
#include "emit-rtl.h"
#include "tm_p.h"
#include "regs.h"
#include "stringpool.h"
#include "attribs.h"
#include "cgraph.h"
#include "internal-fn.h"
#include "diagnostic-core.h"

extern tree tzd_sh_wipe_fn (void);
extern tree tzd_sh_wipe_data_fn (void);
extern tree tzd_vregs_clear_fn (void);
extern void tzd_register_passes (void);
extern void tzd_flow_statics (void);
extern const char *tzd_field_group (tree);
extern const char *tzd_type_name (tree);
extern bool tzd_libd_redirect_p (tree);

namespace {

struct collect_data
{
  hash_set<tree> *seen;
  vec<tree> *order;
};

/* walk_tree callback: collect the variables and parameters in *TP.  */
static tree
collect_decls (tree *tp, int *walk_subtrees, void *data)
{
  collect_data *cd = (collect_data *) ((walk_stmt_info *) data)->info;
  tree t = *tp;
  if (VAR_P (t) || TREE_CODE (t) == PARM_DECL)
    {
      if (!cd->seen->add (t))
	cd->order->safe_push (t);
    }
  else if (TYPE_P (t))
    *walk_subtrees = 0;
  return NULL_TREE;
}

/* Whether the bytes of V, an automatic variable or parameter of the
   current function, are destroyed here.  */
static bool
late_wipe_candidate_p (tree v)
{
  if (VAR_P (v))
    {
      if (!auto_var_in_fn_p (v, current_function_decl)
	  || TREE_STATIC (v) || DECL_EXTERNAL (v) || DECL_HARD_REGISTER (v)
	  || DECL_HAS_VALUE_EXPR_P (v))
	return false;
    }
  else if (TREE_CODE (v) != PARM_DECL || DECL_BY_REFERENCE (v))
    return false;
  if (is_gimple_reg (v))
    return false;
  tree sz = TYPE_SIZE_UNIT (TREE_TYPE (v));
  return sz && TREE_CODE (sz) == INTEGER_CST && !integer_zerop (sz);
}

/* Whether memory of TYPE can have bounds-table entries: it holds a
   pointer somewhere (a managed pointer slot, a host struct's raw pointer
   or a function pointer member, which user code may record).  A managed
   pointer value (the record {addr, base, size}) carries its bounds
   itself: no entry.  The variables this pass handles never have their
   address taken, so nothing else (memcpy, a cast) can put an entry on
   them.  */
static bool
may_have_entries_p (tree type)
{
  type = TYPE_MAIN_VARIANT (type);
  if (POINTER_TYPE_P (type))
    return true;
  if (TZD_MREC_P (type))
    return false;
  if (TREE_CODE (type) == ARRAY_TYPE || TREE_CODE (type) == COMPLEX_TYPE
      || TREE_CODE (type) == VECTOR_TYPE)
    return may_have_entries_p (TREE_TYPE (type));
  if (RECORD_OR_UNION_TYPE_P (type))
    {
      for (tree f = TYPE_FIELDS (type); f; f = DECL_CHAIN (f))
	if (TREE_CODE (f) == FIELD_DECL && may_have_entries_p (TREE_TYPE (f)))
	  return true;
      return false;
    }
  return !(INTEGRAL_TYPE_P (type) || SCALAR_FLOAT_TYPE_P (type));
}

const pass_data pass_data_tzd_late_wipe =
{
  GIMPLE_PASS, "tzdwipe", OPTGROUP_NONE, TV_NONE,
  PROP_cfg | PROP_ssa, 0, 0, 0, 0
};

class pass_tzd_late_wipe : public gimple_opt_pass
{
public:
  pass_tzd_late_wipe (gcc::context *ctxt)
    : gimple_opt_pass (pass_data_tzd_late_wipe, ctxt) {}
  unsigned int execute (function *) final override;
};

unsigned int
pass_tzd_late_wipe::execute (function *fun)
{
  tree wipe_fn = tzd_sh_wipe_fn ();
  hash_set<tree> seen, wiped, returned;
  auto_vec<tree> order, rets_dummy;
  auto_vec<gimple *> returns;
  collect_data cd = { &seen, &order };
  bool any_wipe = false;
  basic_block bb;
  FOR_EACH_BB_FN (bb, fun)
    for (gimple_stmt_iterator gsi = gsi_start_bb (bb); !gsi_end_p (gsi);
	 gsi_next (&gsi))
      {
	gimple *s = gsi_stmt (gsi);
	if (is_gimple_debug (s) || gimple_clobber_p (s))
	  continue;
	if (is_gimple_call (s))
	  {
	    tree fd = gimple_call_fndecl (s);
	    if (fd && DECL_NAME (fd) == DECL_NAME (wipe_fn)
		&& gimple_call_num_args (s) == 2)
	      {
		any_wipe = true;
		tree a = gimple_call_arg (s, 0);
		if (TREE_CODE (a) == ADDR_EXPR)
		  if (tree base = get_base_address (TREE_OPERAND (a, 0)))
		    wiped.add (base);
	      }
	  }
	if (greturn *r = dyn_cast <greturn *> (s))
	  {
	    returns.safe_push (s);
	    if (tree rv = gimple_return_retval (r))
	      {
		collect_data rd = { &returned, &rets_dummy };
		walk_stmt_info wi;
		memset (&wi, 0, sizeof wi);
		wi.info = &rd;
		walk_tree (&rv, collect_decls, &wi, NULL);
	      }
	  }
	walk_stmt_info wi;
	memset (&wi, 0, sizeof wi);
	wi.info = &cd;
	walk_gimple_op (s, collect_decls, &wi);
      }
  /* A parameter in memory is destroyed whether the body uses it or not.  */
  for (tree a = DECL_ARGUMENTS (fun->decl); a; a = DECL_CHAIN (a))
    if (!seen.add (a))
      order.safe_push (a);

  auto_vec<tree> todo;
  hash_map<tree, unsigned> idx;
  for (tree v : order)
    if (late_wipe_candidate_p (v) && !wiped.contains (v)
	&& !returned.contains (v))
      {
	idx.put (v, todo.length ());
	todo.safe_push (v);
      }
  (void) any_wipe;
  bool vregs = !flag_tzd_kernel;
  if (todo.is_empty () && !vregs)
    return 0;

  /* Whose address is still taken after the optimizations: something may
     have copied bounds entries into it (memcpy), whatever its type.  */
  hash_set<tree> escaped;
  for (tree v : todo)
    {
      if (TREE_ADDRESSABLE (v))
	escaped.add (v);
      TREE_ADDRESSABLE (v) = 1;
    }

  /* The wipe of V before GSI's statement; returns its last statement.
     One overwrite with a fixed meaningless value, the byte 0xa5 (TK
     2026-11-17: the two stages, zero and then other bytes, added nothing;
     as a word it is not zero, not a small integer and not an address).
     - Memory that may have bounds entries (a pointer in its type, or
       its address still taken: a copy may have brought entries):
       tzd_sh_wipe (bytes overwritten, entries removed).
     - Otherwise up to 64 bytes of whole words: volatile stores of the
       value; nine wipes in ten were a 24-byte pointer parameter (task
       #69).
     - Otherwise tzd_sh_wipe_data (bytes overwritten, no table work).  */
  tree vword = build_qualified_type (long_unsigned_type_node,
				     TYPE_QUAL_VOLATILE);
  tree refall = build_pointer_type_for_mode (char_type_node, ptr_mode, true);
  auto insert_wipe = [&] (gimple_stmt_iterator *gsi, tree v, location_t loc)
    -> gimple *
    {
      unsigned HOST_WIDE_INT sz = tree_to_uhwi (TYPE_SIZE_UNIT (TREE_TYPE (v)));
      gimple *last = NULL;
      bool entries = may_have_entries_p (TREE_TYPE (v))
		     || escaped.contains (v);
      if (!entries && sz <= 64 && sz % 8 == 0 && DECL_ALIGN (v) >= 64)
	{
	  for (unsigned HOST_WIDE_INT off = 0; off < sz; off += 8)
	    {
	      tree lhs = build2 (MEM_REF, vword, build_fold_addr_expr (v),
				 build_int_cst (refall, off));
	      TREE_THIS_VOLATILE (lhs) = 1;
	      TREE_SIDE_EFFECTS (lhs) = 1;
	      tree val = build_int_cstu (long_unsigned_type_node,
					 HOST_WIDE_INT_UC (0xa5a5a5a5a5a5a5a5));
	      last = gimple_build_assign (lhs, val);
	      gimple_set_location (last, loc);
	      gsi_insert_before (gsi, last, GSI_SAME_STMT);
	    }
	  return last;
	}
      tree fn = entries ? wipe_fn : tzd_sh_wipe_data_fn ();
      last = gimple_build_call (fn, 2, build_fold_addr_expr (v),
				build_int_cstu (size_type_node, sz));
      gimple_set_location (last, loc);
      gsi_insert_before (gsi, last, GSI_SAME_STMT);
      return last;
    };
  /* 1. A wipe before each end-of-storage clobber of a whole variable.  */
  hash_map<gimple *, unsigned> ours;
  FOR_EACH_BB_FN (bb, fun)
    for (gimple_stmt_iterator gsi = gsi_start_bb (bb); !gsi_end_p (gsi);
	 gsi_next (&gsi))
      {
	gimple *s = gsi_stmt (gsi);
	if (!gimple_clobber_p (s, CLOBBER_STORAGE_END))
	  continue;
	tree lhs = gimple_assign_lhs (s);
	unsigned *i = idx.get (lhs);
	if (!i)
	  continue;
	ours.put (insert_wipe (&gsi, lhs, gimple_location (s)), *i);
      }

  /* 2. Which variables can hold data at each point: set by any mention,
     reset by our wipe.  Parameters hold data from the entry.  */
  unsigned n = todo.length ();
  bitmap_obstack obs;
  bitmap_obstack_initialize (&obs);
  int nb = last_basic_block_for_fn (fun);
  auto_vec<bitmap> in (nb), out (nb);
  in.quick_grow_cleared (nb);
  out.quick_grow_cleared (nb);
  FOR_ALL_BB_FN (bb, fun)
    {
      in[bb->index] = BITMAP_ALLOC (&obs);
      out[bb->index] = BITMAP_ALLOC (&obs);
    }
  bitmap entry = out[ENTRY_BLOCK_PTR_FOR_FN (fun)->index];
  for (unsigned i = 0; i < n; i++)
    if (TREE_CODE (todo[i]) == PARM_DECL)
      bitmap_set_bit (entry, i);

  struct mark_data { hash_map<tree, unsigned> *idx; bitmap live; };
  auto mark = [] (tree *tp, int *walk_subtrees, void *data) -> tree
    {
      mark_data *md = (mark_data *) ((walk_stmt_info *) data)->info;
      if (VAR_P (*tp) || TREE_CODE (*tp) == PARM_DECL)
	{
	  if (unsigned *i = md->idx->get (*tp))
	    bitmap_set_bit (md->live, *i);
	}
      else if (TYPE_P (*tp))
	*walk_subtrees = 0;
      return NULL_TREE;
    };
  /* The state after S, given the state LIVE before it.  */
  auto transfer = [&] (gimple *s, bitmap live)
    {
      if (is_gimple_debug (s) || gimple_clobber_p (s))
	return;
      if (unsigned *i = ours.get (s))
	{
	  bitmap_clear_bit (live, *i);
	  return;
	}
      mark_data md = { &idx, live };
      walk_stmt_info wi;
      memset (&wi, 0, sizeof wi);
      wi.info = &md;
      walk_gimple_op (s, mark, &wi);
    };

  int *rpo = XNEWVEC (int, n_basic_blocks_for_fn (fun));
  int nrpo = pre_and_rev_post_order_compute (NULL, rpo, false);
  bitmap tmp = BITMAP_ALLOC (&obs);
  for (bool changed = true; changed;)
    {
      changed = false;
      for (int k = 0; k < nrpo; k++)
	{
	  bb = BASIC_BLOCK_FOR_FN (fun, rpo[k]);
	  edge e;
	  edge_iterator ei;
	  bitmap_clear (in[bb->index]);
	  FOR_EACH_EDGE (e, ei, bb->preds)
	    bitmap_ior_into (in[bb->index], out[e->src->index]);
	  bitmap_copy (tmp, in[bb->index]);
	  for (gimple_stmt_iterator gsi = gsi_start_bb (bb); !gsi_end_p (gsi);
	       gsi_next (&gsi))
	    transfer (gsi_stmt (gsi), tmp);
	  if (!bitmap_equal_p (tmp, out[bb->index]))
	    {
	      bitmap_copy (out[bb->index], tmp);
	      changed = true;
	    }
	}
    }
  free (rpo);

  /* 3. Before each return: what can still hold data there.  */
  for (gimple *r : returns)
    {
      bb = gimple_bb (r);
      bitmap_copy (tmp, in[bb->index]);
      for (gimple_stmt_iterator gsi = gsi_start_bb (bb); gsi_stmt (gsi) != r;
	   gsi_next (&gsi))
	transfer (gsi_stmt (gsi), tmp);
      gimple_stmt_iterator gsi = gsi_for_stmt (r);
      location_t loc = gimple_location (r);
      unsigned i;
      bitmap_iterator bi;
      EXECUTE_IF_SET_IN_BITMAP (tmp, 0, i, bi)
	insert_wipe (&gsi, todo[i], loc);
      if (vregs)
	{
	  gcall *c = gimple_build_call (tzd_vregs_clear_fn (), 0);
	  gimple_set_location (c, loc);
	  gsi_insert_before (&gsi, c, GSI_SAME_STMT);
	}
    }
  bitmap_obstack_release (&obs);
  return TODO_update_ssa_only_virtuals;
}

/* ------------------------------------------------------------------ */
/* tzdstack: the stack memory a function leaves behind (TK 2026-11-17:
   "the discarded part of the stack must be destroyed, or that is where
   the attack comes from"; relying on push/pop to make data go away is not
   accepted).

   What a function wrote below its return address stays there after it
   returns: locals, the register allocator's spill slots (copies of
   register values no variable wipe knows about), the saved copies of the
   caller's callee-saved registers, outgoing arguments -- and, one word
   lower, the return address its own callees used.  The next function
   that leaves a local uninitialized finds it all.  So, after everything
   else (the pass runs after machine reorg, on the final instructions):

   - before every return, the whole frame below the return address is
     overwritten with the wipe value (the byte 0xa5): N bytes, N from the
     frame layout (plus the red zone, plus the alignment padding of a
     realigned frame).  At that point the epilogue has run; the stack
     pointer is at the return address and the frame is below it, dead.
     An interrupt or signal arriving during the loop uses the same dead
     area and is over before the loop goes on.
   - after every call, the word below the stack pointer (the return
     address the callee just used) is zeroed.

   Not covered: memory taken with alloca below the frame (cc1tzd has no
   alloca; variable-length arrays are wiped by the parser), and the
   frames of code not compiled by cc1tzd (the host libc, libc2d's C
   runtime, the kernel's assembly).  Sibling calls would release a frame
   without a return: they are turned off (tzd-opts.cc).

   The loop uses rcx and rsi: call-clobbered, never part of a return
   value, already zeroed by -fzero-call-used-regs; they are zeroed again
   after it.  A function with another register convention
   (no_caller_saved_registers, interrupt) keeps them: they are saved in
   two words below the area and those words zeroed afterwards.  */

const pass_data pass_data_tzd_stack =
{
  RTL_PASS, "tzdstack", OPTGROUP_NONE, TV_NONE, 0, 0, 0, 0, 0
};

class pass_tzd_stack : public rtl_opt_pass
{
public:
  pass_tzd_stack (gcc::context *ctxt)
    : rtl_opt_pass (pass_data_tzd_stack, ctxt) {}
  unsigned int execute (function *) final override;
};

/* An instruction made of assembler TEXT (no operands).  */
static rtx
tzd_asm_pattern (const char *text, bool regs, bool flags)
{
  rtx body = gen_rtx_ASM_OPERANDS (VOIDmode, ggc_strdup (text), "", 0,
				   rtvec_alloc (0), rtvec_alloc (0),
				   rtvec_alloc (0), UNKNOWN_LOCATION);
  MEM_VOLATILE_P (body) = 1;
  if (!flags)
    return body;
  rtx cc = gen_rtx_CLOBBER (VOIDmode, gen_rtx_REG (CCmode, FLAGS_REG));
  if (!regs)
    return gen_rtx_PARALLEL (VOIDmode, gen_rtvec (2, body, cc));
  return gen_rtx_PARALLEL
    (VOIDmode,
     gen_rtvec (4, body,
		gen_rtx_CLOBBER (VOIDmode, gen_rtx_REG (DImode, CX_REG)),
		gen_rtx_CLOBBER (VOIDmode, gen_rtx_REG (DImode, SI_REG)), cc));
}

#define TZD_WIPE_WORD "0xa5a5a5a5a5a5a5a5"

/* The wipe of the N bytes below the stack pointer.  KEEP: rcx and rsi
   must come out unchanged.  */
static rtx
tzd_frame_wipe (HOST_WIDE_INT n, bool keep)
{
  char buf[1400], *p = buf;
  if (keep)
    p += sprintf (p, "movq %%%%rcx, -%ld(%%%%rsp)\n\tmovq %%%%rsi, -%ld(%%%%rsp)\n\t",
		  (long) n + 8, (long) n + 16);
  p += sprintf (p, "movabsq $" TZD_WIPE_WORD ", %%%%rsi");
  if (n <= 64)
    for (HOST_WIDE_INT o = 8; o <= n; o += 8)
      p += sprintf (p, "\n\tmovq %%%%rsi, -%ld(%%%%rsp)", (long) o);
  else
    p += sprintf (p, "\n\tleaq -%ld(%%%%rsp), %%%%rcx\n"
		     "7711:\tmovq %%%%rsi, (%%%%rcx)\n\taddq $8, %%%%rcx\n"
		     "\tcmpq %%%%rsp, %%%%rcx\n\tjb 7711b", (long) n);
  if (keep)
    p += sprintf (p, "\n\tmovq -%ld(%%%%rsp), %%%%rcx\n\tmovq -%ld(%%%%rsp), %%%%rsi"
		     "\n\tmovq $0, -%ld(%%%%rsp)\n\tmovq $0, -%ld(%%%%rsp)",
		  (long) n + 8, (long) n + 16, (long) n + 8, (long) n + 16);
  else
    p += sprintf (p, "\n\txorl %%%%ecx, %%%%ecx\n\txorl %%%%esi, %%%%esi");
  return tzd_asm_pattern (buf, !keep, true);
}

unsigned int
pass_tzd_stack::execute (function *fun)
{
  if (lookup_attribute ("naked", DECL_ATTRIBUTES (fun->decl)))
    return 0;
  HOST_WIDE_INT n = fun->machine->frame.stack_pointer_offset - UNITS_PER_WORD
		    + fun->machine->frame.red_zone_size;
  /* A realigned frame starts up to one alignment unit lower than the
     layout says.  */
  if (crtl->stack_realign_needed)
    n += crtl->stack_alignment_needed / BITS_PER_UNIT;
  n = (n + 7) & ~(HOST_WIDE_INT) 7;
  bool keep = fun->machine->call_saved_registers
	      != TYPE_DEFAULT_CALL_SAVED_REGISTERS
	      || fun->machine->func_type != TYPE_NORMAL;
  for (rtx_insn *insn = get_insns (), *next; insn; insn = next)
    {
      next = NEXT_INSN (insn);
      if (CALL_P (insn))
	{
	  if (SIBLING_CALL_P (insn))
	    {
	      /* (Not expected: -foptimize-sibling-calls is off.)  The
		 frame is gone here too; the argument registers stay.  */
	      if (n > 0)
		emit_insn_before (tzd_frame_wipe (n, true), insn);
	    }
	  else if (!find_reg_note (insn, REG_NORETURN, NULL_RTX))
	    emit_insn_after (tzd_asm_pattern ("movq $0, -8(%%rsp)", false,
					      false), insn);
	}
      else if (JUMP_P (insn) && returnjump_p (insn) && n > 0)
	emit_insn_before (tzd_frame_wipe (n, keep), insn);
    }
  return 0;
}

} // anon namespace

/* ---- The flow record (task #124) ----

   Which functions can a pointer to a member of a group reach?  A
   function that reaches past such a member must be named by the group
   (libc2d reach.c); one that is not stops the program -- on the path
   that goes there, when it runs.  To find them before the program runs,
   every function compiled says in section .tzd_flow (not loaded) where
   its pointers come from and where they go, and the tool that links the
   program (bin/tzd-flow) follows them from the members of each group
   through the whole program.

   A pointer value comes from (its origins):
     S:G     the address of a member of group G, formed here
     P<i>    parameter i          V       the variable arguments
     C<k>    the result of call k
     B<k>    a pointer after the cast of call k (below: b)
     A<m>    the address of local m (its contents are L<m>)
     F:fn    the address of function fn
     &D:s.f  the address of member f of struct s    &Y:v  of global v
     D:s.f   read from member f of a struct s (any object of that type)
     Y:v     read from global v
     X*      read from memory reached through a pointer from X (X**,
	     X***: through a pointer read from there; deeper is X***)
     X+      X after pointer arithmetic: the same memory, another place
   and goes to:
     e X Y       stored where Y is (D:s.f, Y:v, L<m>, X*)
     a X k j     argument j of call k        r X    returned
     b X B<k>    X is cast explicitly to another pointer type in a writer:
		 B<k> is X, or (for the groups this function writes) the
		 pointer of the object around the member
     t X k       the function called by call k (a function pointer)
     c X where [n]  a bounds check on it here: this function may reach
		 past.  With n: the check is on the pointer as it came
		 (not moved), for the n bytes from where it points -- no
		 reach past a member of n bytes or more
     w X where   (kernel mode) a store through it here: this function
		 writes the memory X points to.  Also X = &D:s.f for each
		 member around the one stored into, and &T:s for a store
		 of a whole struct s through a pointer to it (an
		 assignment; memcpy, memmove or memset with a pointer to
		 a struct as the destination)
   with, per function,
     f id nparams variadic names where
     k k d id    call k calls function id       k k i    through a pointer
     s G where n the address of a member (of n bytes) of group G is
		 formed here
     u D:s.f     (kernel mode) member f of struct s, used here, is a
		 pointer with no type (void *)
     h G D:s.f   (kernel mode, the unit of the groups) the group states
		 that a pointer to its memory is kept in member f of
		 struct s, a pointer with no type (// @tzd kept=s.f group=G)
     m           the function is declared with attribute malloc: what
		 it returns is new memory, not what its body took from a
		 free list

   and, per unit,
     n id fn     id is another name of function fn (an alias)
     g G X       (kernel mode, the unit of the groups) the memory at X
		 belongs to group G: &Y:v a variable, &D:s.f a member of
		 each object of struct s, &T:s such an object as a whole,
		 M:name memory that only the run time can tell (the page
		 cache, the page tables)

   One pass over each function's statements, repeated until nothing
   changes: where a value may come from does not depend on the order of
   the statements.  Members are told apart by struct and member name,
   not by object.  Run before any optimization, on every function.  */

extern const char *tzd_fn_tags (const char *fn);
extern bool tzd_new_memory_p (tree fn);

namespace {

typedef std::set<int> ids;

struct flow
{
  std::vector<std::string> names;       /* origin number -> its text */
  std::map<std::string, int> numbers;
  std::map<tree, ids> org;              /* a variable or SSA name */
  std::map<tree, int> local;            /* a local whose address is used */
  std::set<std::string> recs;
  std::vector<std::string> out;
  /* origin -> (bytes checked from it, or -1: any; where) */
  std::map<std::string, std::pair<HOST_WIDE_INT, std::string> > checks;
  /* kernel mode: origin -> where this function stores through it */
  std::map<std::string, std::string> writes;
  /* a variable -> the one statement that sets it (NULL: more than one) */
  std::map<tree, gimple *> def;
  int calls;
  bool changed;
  bool final;                           /* the last round: the checks */
  location_t loc;                       /* of the statement being read */

  flow () : calls (0), changed (false), final (false),
	    loc (UNKNOWN_LOCATION) {}
  int id (const std::string &s)
  {
    std::map<std::string, int>::iterator i = numbers.find (s);
    if (i != numbers.end ())
      return i->second;
    names.push_back (s);
    numbers[s] = names.size () - 1;
    return names.size () - 1;
  }
  void rec (const std::string &s)
  {
    if (recs.insert (s).second)
      out.push_back (s);
  }
};

static std::string flow_field (tree ref);

/* The member of REF is used: a value is stored into it or read from
   it, or its address is formed (in kernel mode a store into a member
   of *p is a store through the address of the member).  A member that
   is a pointer with no type (void *) holds addresses of anything: the
   search for the writers of a group's memory does not follow a pointer
   through it, and says so (record u).  Kernel mode.  */
static void
flow_untyped (flow &F, tree ref)
{
  tree t = TREE_TYPE (TREE_OPERAND (ref, 1));
  if (flag_tzd_kernel && t && TREE_CODE (t) == POINTER_TYPE
      && VOID_TYPE_P (TREE_TYPE (t)))
    F.rec ("u " + flow_field (ref));
}

/* Can a value of TYPE be or hold a pointer?  */
bool
flow_type_p (tree type)
{
  return type && (POINTER_TYPE_P (type) || AGGREGATE_TYPE_P (type));
}

std::string
flow_where (location_t loc)
{
  expanded_location x = expand_location (loc);
  if (!x.file)
    return "?";
  std::string s = lbasename (x.file);
  for (size_t i = 0; i < s.size (); i++)
    if (ISSPACE (s[i]) || s[i] == '"' || s[i] == '\\')
      s[i] = '_';
  return s + ":" + std::to_string (x.line);
}

/* This translation unit, for the names of its static functions and
   variables.  */
const char *
flow_unit (void)
{
  static char tag[20];
  if (!tag[0])
    {
      char *full = lrealpath (main_input_filename);
      sprintf (tag, "%08x", (unsigned) crc32_string (0, full));
      free (full);
    }
  return tag;
}

std::string
flow_decl_id (tree d)
{
  if (!DECL_NAME (d))
    return std::string ("anon") + std::to_string (DECL_UID (d)) + "@"
	   + flow_unit ();
  if (TREE_PUBLIC (d) || DECL_EXTERNAL (d))
    {
      const char *n = IDENTIFIER_POINTER (DECL_ASSEMBLER_NAME (d));
      return n[0] == '*' ? n + 1 : n;
    }
  std::string s = IDENTIFIER_POINTER (DECL_NAME (d));
  /* A static local of a function: one per function.  */
  if (VAR_P (d) && DECL_CONTEXT (d)
      && TREE_CODE (DECL_CONTEXT (d)) == FUNCTION_DECL)
    s += "." + std::to_string (DECL_UID (d));
  return s + "@" + flow_unit ();
}

/* A member the compiler made (the parts of a pointer value, the records
   of its own calls): no member of the program.  */
bool
flow_own_field_p (tree ref)
{
  tree f = TREE_OPERAND (ref, 1);
  tree st = TREE_TYPE (TREE_OPERAND (ref, 0));
  return TZD_MREC_P (st) || DECL_SOURCE_LOCATION (f) <= BUILTINS_LOCATION
	 || DECL_ARTIFICIAL (f);
}

std::string
flow_field (tree ref)
{
  tree f = TREE_OPERAND (ref, 1);
  tree st = DECL_CONTEXT (f);
  const char *sn = st ? tzd_type_name (st) : NULL;
  std::string s = "D:";
  if (sn)
    s += sn;
  else
    {
      /* A struct without a name: where it is written.  */
      expanded_location x = expand_location (DECL_SOURCE_LOCATION (f));
      s += std::string ("@") + (x.file ? lbasename (x.file) : "?") + ":"
	   + std::to_string (x.line);
    }
  s += ".";
  if (DECL_NAME (f))
    s += IDENTIFIER_POINTER (DECL_NAME (f));
  else
    s += "@" + std::to_string (tree_to_uhwi (bit_position (f)));
  for (size_t i = 0; i < s.size (); i++)
    if (ISSPACE (s[i]))
      s[i] = '_';
  return s;
}

/* How many levels of "read through a pointer" are told apart.  */
#define FLOW_DEPTH 3

/* What is read through a pointer from X, or stored where X points.  */
bool
flow_star (flow &F, int x, int *r)
{
  std::string n = F.names[x];
  if (n[0] == 'F')
    return false;
  if (n[n.size () - 1] == '+')
    n.erase (n.size () - 1);
  if (n[0] == '&')
    *r = F.id (n.substr (1));
  else if (n[0] == 'A')
    *r = F.id ("L" + n.substr (1));
  else
    {
      size_t d = 0;
      while (d < n.size () && n[n.size () - 1 - d] == '*')
	d++;
      *r = F.id (d >= FLOW_DEPTH ? n : n + "*");
    }
  return true;
}

/* Origins O after pointer arithmetic.  */
void
flow_move (flow &F, ids &o)
{
  ids m;
  for (ids::iterator i = o.begin (); i != o.end (); ++i)
    {
      std::string n = F.names[*i];
      m.insert (n[0] == 'F' || n[n.size () - 1] == '+' ? *i : F.id (n + "+"));
    }
  o.swap (m);
}

bool
flow_local_p (tree d)
{
  return (VAR_P (d) && !is_global_var (d)) || TREE_CODE (d) == PARM_DECL
	 || TREE_CODE (d) == RESULT_DECL;
}

int
flow_local (flow &F, tree d)
{
  std::map<tree, int>::iterator i = F.local.find (d);
  if (i != F.local.end ())
    return i->second;
  int m = F.local.size ();
  F.local[d] = m;
  F.changed = true;
  return m;
}

void flow_org (flow &, tree, ids &);

/* The origins of the address of REF.  */
void
flow_addr (flow &F, tree ref, ids &out)
{
  if (TREE_CODE (ref) == FUNCTION_DECL)
    {
      out.insert (F.id ("F:" + flow_decl_id (ref)));
      return;
    }
  /* An element of an array is the array, at another place in it.  */
  bool moved = false;
  while (TREE_CODE (ref) == ARRAY_REF || TREE_CODE (ref) == ARRAY_RANGE_REF
	 || TREE_CODE (ref) == VIEW_CONVERT_EXPR
	 || TREE_CODE (ref) == REALPART_EXPR
	 || TREE_CODE (ref) == IMAGPART_EXPR
	 || (TREE_CODE (ref) == COMPONENT_REF && flow_own_field_p (ref)))
    {
      if (TREE_CODE (ref) == IMAGPART_EXPR
	  || ((TREE_CODE (ref) == ARRAY_REF
	       || TREE_CODE (ref) == ARRAY_RANGE_REF)
	      && !integer_zerop (TREE_OPERAND (ref, 1))))
	moved = true;
      ref = TREE_OPERAND (ref, 0);
    }
  ids a;
  if (TREE_CODE (ref) == COMPONENT_REF)
    {
      /* A member: a pointer with the member's own bounds, whatever the
	 struct was reached with.  */
      tree f = TREE_OPERAND (ref, 1);
      const char *g = tzd_field_group (f);
      if (g)
	{
	  a.insert (F.id (std::string ("S:") + g));
	  F.rec (std::string ("s ") + g + " " + flow_where (F.loc) + " "
		 + (DECL_SIZE_UNIT (f) && tree_fits_uhwi_p (DECL_SIZE_UNIT (f))
		    ? std::to_string (tree_to_uhwi (DECL_SIZE_UNIT (f)))
		    : std::string ("0")));
	}
      a.insert (F.id ("&" + flow_field (ref)));
      flow_untyped (F, ref);
    }
  else if (TREE_CODE (ref) == MEM_REF || TREE_CODE (ref) == TARGET_MEM_REF)
    {
      if (TREE_CODE (ref) == TARGET_MEM_REF
	  || !integer_zerop (TREE_OPERAND (ref, 1)))
	moved = true;
      flow_org (F, TREE_OPERAND (ref, 0), a);
    }
  else if (DECL_P (ref) && flow_local_p (ref))
    a.insert (F.id ("A" + std::to_string (flow_local (F, ref))));
  else if (VAR_P (ref))
    a.insert (F.id ("&Y:" + flow_decl_id (ref)));
  if (moved)
    flow_move (F, a);
  out.insert (a.begin (), a.end ());
}

/* The origins of what is read from memory at REF.  */
void
flow_load (flow &F, tree ref, ids &out)
{
  while (TREE_CODE (ref) == ARRAY_REF || TREE_CODE (ref) == ARRAY_RANGE_REF
	 || TREE_CODE (ref) == VIEW_CONVERT_EXPR
	 || TREE_CODE (ref) == REALPART_EXPR
	 || TREE_CODE (ref) == IMAGPART_EXPR
	 || TREE_CODE (ref) == BIT_FIELD_REF
	 || (TREE_CODE (ref) == COMPONENT_REF && flow_own_field_p (ref)))
    ref = TREE_OPERAND (ref, 0);
  if (TREE_CODE (ref) == COMPONENT_REF)
    {
      out.insert (F.id (flow_field (ref)));
      flow_untyped (F, ref);
    }
  else if (TREE_CODE (ref) == MEM_REF || TREE_CODE (ref) == TARGET_MEM_REF)
    {
      ids a;
      int r;
      flow_org (F, TREE_OPERAND (ref, 0), a);
      for (ids::iterator i = a.begin (); i != a.end (); ++i)
	if (flow_star (F, *i, &r))
	  out.insert (r);
    }
  else if (DECL_P (ref) && flow_local_p (ref))
    {
      std::map<tree, ids>::iterator i = F.org.find (ref);
      if (i != F.org.end ())
	out.insert (i->second.begin (), i->second.end ());
      std::map<tree, int>::iterator l = F.local.find (ref);
      if (l != F.local.end ())
	out.insert (F.id ("L" + std::to_string (l->second)));
    }
  else if (VAR_P (ref))
    out.insert (F.id ("Y:" + flow_decl_id (ref)));
}

/* The origins of value E.  */
void
flow_org (flow &F, tree e, ids &out)
{
  if (!e)
    return;
  switch (TREE_CODE (e))
    {
    case SSA_NAME:
      {
	std::map<tree, ids>::iterator i = F.org.find (e);
	if (i != F.org.end ())
	  out.insert (i->second.begin (), i->second.end ());
      }
      break;
    case ADDR_EXPR:
      flow_addr (F, TREE_OPERAND (e, 0), out);
      break;
    case POINTER_PLUS_EXPR:
      {
	ids a;
	flow_org (F, TREE_OPERAND (e, 0), a);
	if (!integer_zerop (TREE_OPERAND (e, 1)))
	  flow_move (F, a);
	out.insert (a.begin (), a.end ());
      }
      break;
    CASE_CONVERT:
    case VIEW_CONVERT_EXPR:
    case NON_LVALUE_EXPR:
    case OBJ_TYPE_REF:
      if (flow_type_p (TREE_TYPE (TREE_OPERAND (e, 0))))
	flow_org (F, TREE_OPERAND (e, 0), out);
      break;
    case COND_EXPR:
      flow_org (F, TREE_OPERAND (e, 1), out);
      flow_org (F, TREE_OPERAND (e, 2), out);
      break;
    case CONSTRUCTOR:
      {
	unsigned i;
	tree v;
	FOR_EACH_CONSTRUCTOR_VALUE (CONSTRUCTOR_ELTS (e), i, v)
	  if (flow_type_p (TREE_TYPE (v)))
	    flow_org (F, v, out);
      }
      break;
    case VAR_DECL:
    case PARM_DECL:
    case RESULT_DECL:
    case COMPONENT_REF:
    case ARRAY_REF:
    case ARRAY_RANGE_REF:
    case MEM_REF:
    case TARGET_MEM_REF:
    case BIT_FIELD_REF:
    case REALPART_EXPR:
    case IMAGPART_EXPR:
      flow_load (F, e, out);
      break;
    default:
      break;
    }
}

/* Value origins O go to where lvalue L is.  */
void
flow_store (flow &F, tree l, const ids &o)
{
  if (o.empty ())
    return;
  tree ref = l;
  while (TREE_CODE (ref) == ARRAY_REF || TREE_CODE (ref) == ARRAY_RANGE_REF
	 || TREE_CODE (ref) == VIEW_CONVERT_EXPR
	 || TREE_CODE (ref) == REALPART_EXPR
	 || TREE_CODE (ref) == IMAGPART_EXPR
	 || TREE_CODE (ref) == BIT_FIELD_REF
	 || (TREE_CODE (ref) == COMPONENT_REF && flow_own_field_p (ref)))
    ref = TREE_OPERAND (ref, 0);
  ids to;
  if (TREE_CODE (ref) == SSA_NAME || (DECL_P (ref) && flow_local_p (ref)))
    {
      ids &d = F.org[ref];
      size_t n = d.size ();
      d.insert (o.begin (), o.end ());
      if (d.size () != n)
	F.changed = true;
      return;
    }
  if (TREE_CODE (ref) == COMPONENT_REF)
    {
      to.insert (F.id (flow_field (ref)));
      flow_untyped (F, ref);
    }
  else if (TREE_CODE (ref) == MEM_REF || TREE_CODE (ref) == TARGET_MEM_REF)
    {
      ids a;
      int r;
      flow_org (F, TREE_OPERAND (ref, 0), a);
      for (ids::iterator i = a.begin (); i != a.end (); ++i)
	if (flow_star (F, *i, &r))
	  to.insert (r);
    }
  else if (VAR_P (ref))
    to.insert (F.id ("Y:" + flow_decl_id (ref)));
  for (ids::const_iterator i = o.begin (); i != o.end (); ++i)
    for (ids::iterator j = to.begin (); j != to.end (); ++j)
      if (*i != *j)
	F.rec ("e " + F.names[*i] + " " + F.names[*j]);
}

/* Value origins O are stored through the pointer SLOT.  */
void
flow_store_at (flow &F, tree slot, const ids &o)
{
  ids a;
  int r;
  flow_org (F, slot, a);
  for (ids::iterator j = a.begin (); j != a.end (); ++j)
    if (flow_star (F, *j, &r))
      for (ids::const_iterator i = o.begin (); i != o.end (); ++i)
	if (*i != r)
	  F.rec ("e " + F.names[*i] + " " + F.names[r]);
}

void
flow_load_at (flow &F, tree slot, ids &out)
{
  ids a;
  int r;
  flow_org (F, slot, a);
  for (ids::iterator j = a.begin (); j != a.end (); ++j)
    if (flow_star (F, *j, &r))
      out.insert (r);
}

/* Are the flow records written?  User space: always.  Kernel mode: when
   the environment has TZD_KERNEL_FLOW (task #144: the search is being
   brought to the kernel; the records cost build time and are read by
   bin/tzd-flow only).  */
bool
flow_on_p (void)
{
  static int kernel_flow = -1;
  if (kernel_flow < 0)
    kernel_flow = getenv ("TZD_KERNEL_FLOW") != NULL;
  return (!flag_tzd_kernel || kernel_flow) && !flag_tzd_mpx && !seen_error ();
}

bool
flow_name_p (tree fd, const char *name)
{
  return fd && DECL_NAME (fd)
	 && strcmp (IDENTIFIER_POINTER (DECL_NAME (fd)), name) == 0;
}

/* A function of the runtime that the compiler calls on its own.  */
bool
flow_runtime_p (tree fd)
{
  if (!fd || !DECL_NAME (fd) || !DECL_ARTIFICIAL (fd)
      || DECL_SOURCE_LOCATION (fd) > BUILTINS_LOCATION)
    return false;
  /* __builtin_memcpy & co. written in the program go to the checked
     versions: calls of the program.  */
  if (tzd_libd_redirect_p (fd))
    return false;
  const char *n = IDENTIFIER_POINTER (DECL_NAME (fd));
  return startswith (n, "tzd_") || startswith (n, "__tzd_");
}

/* Kernel mode (task #144): S is a call of memcpy, memmove or memset.
   When the destination is a pointer to a struct, the call stores into
   an object of that type -- all its members, as far as the search
   knows (record w &T:type).  The first argument is the pointer as the
   runtime takes it (address, base, size): back to the pointer its
   address was made from, through the conversions to void *.  */
static void
flow_whole_store (flow &F, gcall *s)
{
  tree a = gimple_call_arg (s, 0);
  if (VAR_P (a) && RECORD_OR_UNION_TYPE_P (TREE_TYPE (a)))
    {
      /* The one assignment to the record's address in the function
	 (the record is a temporary made for this call).  It is not
	 always in the block of the call: in a function with a name the
	 grant for the call stands in between, under a test.  */
      tree v = NULL_TREE;
      int n = 0;
      basic_block bb;
      FOR_EACH_BB_FN (bb, cfun)
	for (gimple_stmt_iterator gsi = gsi_start_bb (bb); !gsi_end_p (gsi);
	     gsi_next (&gsi))
	  {
	    gimple *d = gsi_stmt (gsi);
	    if (!is_gimple_assign (d) || gimple_clobber_p (d))
	      continue;
	    tree l = gimple_assign_lhs (d);
	    if (l == a)
	      n += 2;
	    else if (TREE_CODE (l) == COMPONENT_REF && TREE_OPERAND (l, 0) == a
		     && DECL_NAME (TREE_OPERAND (l, 1))
		     && strcmp (IDENTIFIER_POINTER
				  (DECL_NAME (TREE_OPERAND (l, 1))),
				"addr") == 0)
	      {
		n++;
		if (gimple_assign_single_p (d))
		  v = gimple_assign_rhs1 (d);
	      }
	  }
      a = n == 1 ? v : NULL_TREE;
    }
  for (int depth = 0; a && depth < 8; depth++)
    {
      tree t = TREE_TYPE (a);
      if (POINTER_TYPE_P (t) && RECORD_OR_UNION_TYPE_P (TREE_TYPE (t)))
	{
	  const char *tn = tzd_type_name (TREE_TYPE (t));
	  if (tn)
	    {
	      std::string x = std::string ("&T:") + tn;
	      for (size_t i = 0; i < x.size (); i++)
		if (ISSPACE (x[i]))
		  x[i] = '_';
	      if (!F.writes.count (x))
		F.writes[x] = flow_where (gimple_location (s));
	    }
	  return;
	}
      if (TREE_CODE (a) != SSA_NAME)
	return;
      gimple *d = SSA_NAME_DEF_STMT (a);
      if (!d || !is_gimple_assign (d)
	  || !(CONVERT_EXPR_CODE_P (gimple_assign_rhs_code (d))
	       || gimple_assign_single_p (d)))
	return;
      a = gimple_assign_rhs1 (d);
    }
}

void
flow_call (flow &F, gcall *s, int k)
{
  tree lhs = gimple_call_lhs (s);
  tree fd = gimple_call_fndecl (s);
  unsigned n = gimple_call_num_args (s);
  ids o;
  if (flag_tzd_kernel && F.final && n >= 1
      && (flow_name_p (fd, "tzd_memcpy") || flow_name_p (fd, "tzd_memmove")
	  || flow_name_p (fd, "tzd_memset")))
    flow_whole_store (F, s);
  if (gimple_call_internal_p (s))
    {
      /* va_arg (ap): read from where ap is.  */
      if (gimple_call_internal_fn (s) == IFN_VA_ARG && lhs && n >= 1)
	{
	  flow_load_at (F, gimple_call_arg (s, 0), o);
	  flow_store (F, lhs, o);
	}
      return;
    }
  if (fd && fndecl_built_in_p (fd, BUILT_IN_NORMAL))
    switch (DECL_FUNCTION_CODE (fd))
      {
      case BUILT_IN_VA_START:
	if (n >= 1)
	  {
	    o.insert (F.id ("V"));
	    flow_store_at (F, gimple_call_arg (s, 0), o);
	  }
	return;
      case BUILT_IN_VA_COPY:
	if (n >= 2)
	  {
	    flow_load_at (F, gimple_call_arg (s, 1), o);
	    flow_store_at (F, gimple_call_arg (s, 0), o);
	  }
	return;
      case BUILT_IN_VA_END:
      case BUILT_IN_DWARF_CFA:
      case BUILT_IN_TRAP:
      case BUILT_IN_UNREACHABLE:
      case BUILT_IN_EXPECT:
	return;
      case BUILT_IN_MEMCPY:
      case BUILT_IN_MEMMOVE:
      case BUILT_IN_MEMPCPY:
	/* A copy the compiler makes: the pointers in the bytes go along.  */
	if (n >= 2)
	  {
	    flow_load_at (F, gimple_call_arg (s, 1), o);
	    flow_store_at (F, gimple_call_arg (s, 0), o);
	  }
	break;
      default:
	break;
      }
  if (fd && fndecl_built_in_p (fd))
    {
      /* Another function of the compiler itself (an atomic operation, a
	 copy, alloca): no function of the program, and no call of one.
	 An atomic operation reads or writes where its first argument
	 points.  */
      int c = fndecl_built_in_p (fd, BUILT_IN_NORMAL)
	      ? (int) DECL_FUNCTION_CODE (fd) : -1;
      bool load = false, store = false, cmp = false;
      if (c >= BUILT_IN_ATOMIC_LOAD_N && c <= BUILT_IN_ATOMIC_LOAD_16)
	load = true;
      else if (c >= BUILT_IN_ATOMIC_STORE_N && c <= BUILT_IN_ATOMIC_STORE_16)
	store = true;
      else if ((c >= BUILT_IN_ATOMIC_EXCHANGE_N
		&& c <= BUILT_IN_ATOMIC_EXCHANGE_16)
	       || (c >= BUILT_IN_SYNC_LOCK_TEST_AND_SET_N
		   && c <= BUILT_IN_SYNC_LOCK_TEST_AND_SET_16))
	load = store = true;
      else if (c >= BUILT_IN_ATOMIC_COMPARE_EXCHANGE_N
	       && c <= BUILT_IN_ATOMIC_COMPARE_EXCHANGE_16)
	cmp = true;
      else if ((c >= BUILT_IN_SYNC_VAL_COMPARE_AND_SWAP_N
		&& c <= BUILT_IN_SYNC_VAL_COMPARE_AND_SWAP_16)
	       || (c >= BUILT_IN_SYNC_BOOL_COMPARE_AND_SWAP_N
		   && c <= BUILT_IN_SYNC_BOOL_COMPARE_AND_SWAP_16))
	{
	  /* (ptr, old, new) */
	  if (n >= 3)
	    {
	      ids v;
	      flow_org (F, gimple_call_arg (s, 2), v);
	      flow_store_at (F, gimple_call_arg (s, 0), v);
	    }
	  load = true;
	}
      ids r;
      if (cmp && n >= 3)
	{
	  /* (ptr, expected, desired, ...): desired goes to *ptr, and
	     what *ptr holds to *expected.  */
	  ids v, w;
	  flow_org (F, gimple_call_arg (s, 2), v);
	  flow_store_at (F, gimple_call_arg (s, 0), v);
	  flow_load_at (F, gimple_call_arg (s, 0), w);
	  flow_store_at (F, gimple_call_arg (s, 1), w);
	}
      else if (load || store)
	{
	  if (load && n >= 1)
	    flow_load_at (F, gimple_call_arg (s, 0), r);
	  if (store && n >= 2)
	    {
	      ids v;
	      flow_org (F, gimple_call_arg (s, 1), v);
	      flow_store_at (F, gimple_call_arg (s, 0), v);
	    }
	}
      else
	{
	  /* Any other: what it returns is made from its arguments.  */
	  for (unsigned j = 0; j < n; j++)
	    if (flow_type_p (TREE_TYPE (gimple_call_arg (s, j))))
	      flow_org (F, gimple_call_arg (s, j), r);
	  flow_move (F, r);
	}
      if (lhs && flow_type_p (TREE_TYPE (lhs)))
	flow_store (F, lhs, r);
      return;
    }
  if (flow_runtime_p (fd))
    {
      const char *nm = IDENTIFIER_POINTER (DECL_NAME (fd));
      if (startswith (nm, "tzd_sh_load") && lhs && n >= 1)
	{
	  flow_load_at (F, gimple_call_arg (s, 0), o);
	  flow_store (F, lhs, o);
	}
      else if ((flow_name_p (fd, "tzd_sh_store")
		|| flow_name_p (fd, "tzd_sh_record_typed")
		|| flow_name_p (fd, "tzd_sh_xchg")) && n >= 2)
	{
	  if (lhs)
	    {
	      flow_load_at (F, gimple_call_arg (s, 0), o);
	      flow_store (F, lhs, o);
	      o.clear ();
	    }
	  flow_org (F, gimple_call_arg (s, 1), o);
	  flow_store_at (F, gimple_call_arg (s, 0), o);
	}
      else if (flow_name_p (fd, "tzd_reach_back") && lhs && n >= 1)
	{
	  /* An explicit cast to another pointer type in a writer: for a
	     group this function writes, the result is the enclosing
	     object's pointer, no longer the member's (libc2d reach.c).  */
	  std::string b = "B" + std::to_string (k);
	  flow_org (F, gimple_call_arg (s, 0), o);
	  for (ids::iterator i = o.begin (); i != o.end (); ++i)
	    if (F.names[*i][0] != 'F')
	      F.rec ("b " + F.names[*i] + " " + b);
	  o.clear ();
	  o.insert (F.id (b));
	  flow_store (F, lhs, o);
	}
      else if (startswith (nm, "tzd_sh_copy") && n >= 2)
	{
	  /* The pointers in the bytes copied go along.  */
	  flow_load_at (F, gimple_call_arg (s, 1), o);
	  flow_store_at (F, gimple_call_arg (s, 0), o);
	}
      else if (flag_tzd_kernel
	       && (flow_name_p (fd, "tzd_grp_store")
		   || flow_name_p (fd, "tzd_grp_store_range")) && n >= 1)
	{
	  /* Kernel mode: tzd_grp_store (address, who) and
	     tzd_grp_store_range (address, n, who) stand before every
	     store through a pointer: this function writes where the
	     address points (record w; task #144).  */
	  if (!F.final)
	    return;
	  /* The address was kept as an integer for the test in front of
	     the call: back to the pointer it was made from.  */
	  tree a = gimple_call_arg (s, 0);
	  for (int depth = 0; depth < 8; depth++)
	    {
	      gimple *d = NULL;
	      if (TREE_CODE (a) == SSA_NAME)
		d = SSA_NAME_DEF_STMT (a);
	      else if (VAR_P (a) && F.def.count (a))
		d = F.def[a];
	      if (!d || !is_gimple_assign (d)
		  || !(CONVERT_EXPR_CODE_P (gimple_assign_rhs_code (d))
		       || gimple_assign_single_p (d)))
		break;
	      a = gimple_assign_rhs1 (d);
	    }
	  flow_org (F, a, o);
	  for (ids::iterator i = o.begin (); i != o.end (); ++i)
	    {
	      const std::string &x = F.names[*i];
	      if (x[0] == 'F' || x[0] == 'A')
		continue;
	      if (!F.writes.count (x))
		F.writes[x] = flow_where (gimple_location (s));
	    }
	  /* A store into a member of *q is a store through q: q may
	     point at a member that is a struct, or at an element of a
	     member that is an array of structs (q = &p->lim[i];
	     q->cur = v writes lim of *p), and then the names of the
	     members below do not say whose memory this is.  */
	  if (TREE_CODE (a) == ADDR_EXPR)
	    {
	      tree ref = TREE_OPERAND (a, 0);
	      bool member = false;
	      for (; handled_component_p (ref); ref = TREE_OPERAND (ref, 0))
		member = true;
	      if (member && TREE_CODE (ref) == MEM_REF)
		{
		  ids ob;
		  flow_org (F, TREE_OPERAND (ref, 0), ob);
		  for (ids::iterator i = ob.begin (); i != ob.end (); ++i)
		    {
		      const std::string &x = F.names[*i];
		      if (x[0] == 'F' || x[0] == 'A')
			continue;
		      if (!F.writes.count (x))
			F.writes[x] = flow_where (gimple_location (s));
		    }
		}
	    }
	  /* A member of a member: the store is into each of the members
	     around it too (p->a.b = v writes a of *p).  */
	  if (TREE_CODE (a) == ADDR_EXPR)
	    for (tree ref = TREE_OPERAND (a, 0); handled_component_p (ref);
		 ref = TREE_OPERAND (ref, 0))
	      if (TREE_CODE (ref) == COMPONENT_REF && !flow_own_field_p (ref))
		{
		  std::string x = "&" + flow_field (ref);
		  if (!F.writes.count (x))
		    F.writes[x] = flow_where (gimple_location (s));
		}
	  /* A store of a whole struct (tzd_grp_store_range) through a
	     pointer to it: into an object of that type, all its members
	     (&T:type).  */
	  if (flow_name_p (fd, "tzd_grp_store_range")
	      && POINTER_TYPE_P (TREE_TYPE (a))
	      && RECORD_OR_UNION_TYPE_P (TREE_TYPE (TREE_TYPE (a))))
	    {
	      const char *tn = tzd_type_name (TREE_TYPE (TREE_TYPE (a)));
	      if (tn)
		{
		  std::string x = std::string ("&T:") + tn;
		  for (size_t i = 0; i < x.size (); i++)
		    if (ISSPACE (x[i]))
		      x[i] = '_';
		  if (!F.writes.count (x))
		    F.writes[x] = flow_where (gimple_location (s));
		}
	    }
	}
      else if ((flow_name_p (fd, "tzd_bounds_fail")
		|| (flag_tzd_kernel && flow_name_p (fd, "tzd_trap_bounds")))
	       && n >= 3)
	{
	  /* tzd_bounds_fail (msg, address, base, size, n, who): the
	     access is the n bytes at the address.  When the address is
	     the pointer as it came plus a constant (a member of what it
	     points to, an element at a constant index), the access ends
	     that many bytes from where the pointer points.  */
	  tree a = gimple_call_arg (s, 1);
	  HOST_WIDE_INT ext = -1;
	  /* Read in the last round, when every origin is known.  */
	  if (!F.final)
	    return;
	  if (n >= 5 && tree_fits_uhwi_p (gimple_call_arg (s, 4))
	      && tree_to_uhwi (gimple_call_arg (s, 4)) < (1 << 30))
	    {
	      ext = tree_to_uhwi (gimple_call_arg (s, 4));
	      gimple *d = NULL;
	      if (TREE_CODE (a) == SSA_NAME)
		d = SSA_NAME_DEF_STMT (a);
	      else if (VAR_P (a) && F.def.count (a))
		d = F.def[a];
	      if (d)
		{
		  if (is_gimple_assign (d)
		      && gimple_assign_rhs_code (d) == POINTER_PLUS_EXPR
		      && tree_fits_uhwi_p (gimple_assign_rhs2 (d))
		      && tree_to_uhwi (gimple_assign_rhs2 (d)) < (1 << 30))
		    {
		      ext += tree_to_uhwi (gimple_assign_rhs2 (d));
		      a = gimple_assign_rhs1 (d);
		    }
		}
	    }
	  flow_org (F, a, o);
	  for (ids::iterator i = o.begin (); i != o.end (); ++i)
	    {
	      const std::string &x = F.names[*i];
	      if (x[0] == 'F' || x[0] == '&' || x[0] == 'A')
		continue;
	      /* One record per origin: the farthest.  */
	      HOST_WIDE_INT e = x[x.size () - 1] == '+' ? -1 : ext;
	      std::map<std::string, std::pair<HOST_WIDE_INT, std::string> >
		::iterator c = F.checks.find (x);
	      if (c == F.checks.end ())
		F.checks[x] = std::make_pair
		  (e, flow_where (gimple_location (s)));
	      else if (c->second.first != -1
		       && (e == -1 || e > c->second.first))
		c->second = std::make_pair
		  (e, flow_where (gimple_location (s)));
	    }
	}
      return;
    }
  /* A call of the program.  */
  std::string ks = std::to_string (k);
  if (fd)
    F.rec ("k " + ks + " d " + flow_decl_id (fd));
  else
    {
      F.rec ("k " + ks + " i");
      flow_org (F, gimple_call_fn (s), o);
      for (ids::iterator i = o.begin (); i != o.end (); ++i)
	F.rec ("t " + F.names[*i] + " " + ks);
      o.clear ();
    }
  for (unsigned j = 0; j < n; j++)
    {
      tree a = gimple_call_arg (s, j);
      if (!flow_type_p (TREE_TYPE (a)))
	continue;
      ids ao;
      flow_org (F, a, ao);
      for (ids::iterator i = ao.begin (); i != ao.end (); ++i)
	F.rec ("a " + F.names[*i] + " " + ks + " " + std::to_string (j));
    }
  if (lhs && flow_type_p (TREE_TYPE (lhs)))
    {
      o.insert (F.id ("C" + ks));
      flow_store (F, lhs, o);
    }
}

void
flow_stmt (flow &F, gimple *s, int k)
{
  if (is_gimple_debug (s) || gimple_clobber_p (s))
    return;
  F.loc = gimple_location (s);
  if (tree l = gimple_get_lhs (s))
    if (VAR_P (l))
      {
	std::map<tree, gimple *>::iterator d = F.def.find (l);
	if (d == F.def.end ())
	  F.def[l] = s;
	else if (d->second != s)
	  d->second = NULL;
      }
  if (gcall *c = dyn_cast <gcall *> (s))
    {
      flow_call (F, c, k);
      return;
    }
  if (greturn *r = dyn_cast <greturn *> (s))
    {
      tree v = gimple_return_retval (r);
      if (v && flow_type_p (TREE_TYPE (v)))
	{
	  ids o;
	  flow_org (F, v, o);
	  for (ids::iterator i = o.begin (); i != o.end (); ++i)
	    F.rec ("r " + F.names[*i]);
	}
      return;
    }
  if (!is_gimple_assign (s))
    return;
  tree lhs = gimple_assign_lhs (s);
  if (!flow_type_p (TREE_TYPE (lhs)))
    return;
  ids o;
  switch (gimple_assign_rhs_code (s))
    {
    case POINTER_PLUS_EXPR:
      flow_org (F, gimple_assign_rhs1 (s), o);
      if (!integer_zerop (gimple_assign_rhs2 (s)))
	flow_move (F, o);
      break;
    CASE_CONVERT:
    case VIEW_CONVERT_EXPR:
      if (flow_type_p (TREE_TYPE (gimple_assign_rhs1 (s))))
	flow_org (F, gimple_assign_rhs1 (s), o);
      break;
    case COND_EXPR:
      flow_org (F, gimple_assign_rhs2 (s), o);
      flow_org (F, gimple_assign_rhs3 (s), o);
      break;
    case MIN_EXPR:
    case MAX_EXPR:
      flow_org (F, gimple_assign_rhs1 (s), o);
      flow_org (F, gimple_assign_rhs2 (s), o);
      break;
    default:
      if (gimple_assign_single_p (s))
	flow_org (F, gimple_assign_rhs1 (s), o);
      break;
    }
  flow_store (F, lhs, o);
}

/* The initializer INIT of a variable with static storage: what it puts
   where TO is (a member of a struct has its own place).  */
void
flow_init (flow &F, const std::string &to, tree init)
{
  if (!init || init == error_mark_node)
    return;
  if (TREE_CODE (init) == CONSTRUCTOR)
    {
      unsigned i;
      tree ix, v;
      FOR_EACH_CONSTRUCTOR_ELT (CONSTRUCTOR_ELTS (init), i, ix, v)
	if (ix && TREE_CODE (ix) == FIELD_DECL && DECL_CONTEXT (ix)
	    && !TZD_MREC_P (DECL_CONTEXT (ix)) && !DECL_ARTIFICIAL (ix))
	  {
	    tree ref = build3 (COMPONENT_REF, TREE_TYPE (ix),
			       build0 (PLACEHOLDER_EXPR, DECL_CONTEXT (ix)),
			       ix, NULL_TREE);
	    flow_init (F, flow_field (ref), v);
	    flow_untyped (F, ref);
	  }
	else
	  flow_init (F, to, v);
      return;
    }
  if (!flow_type_p (TREE_TYPE (init)))
    return;
  ids o;
  flow_org (F, init, o);
  for (ids::iterator i = o.begin (); i != o.end (); ++i)
    if (F.names[*i] != to)
      F.rec ("e " + F.names[*i] + " " + to);
}

/* The variables of the unit that start with pointers in them (a table
   of functions), once per unit: the record of a function "<init>".  */
void
flow_statics (void)
{
  flow F;
  F.calls = 0;
  F.loc = UNKNOWN_LOCATION;
  varpool_node *v;
  FOR_EACH_VARIABLE (v)
    {
      tree d = v->decl;
      if (!DECL_INITIAL (d) || DECL_ARTIFICIAL (d)
	  || !flow_type_p (TREE_TYPE (d)))
	continue;
      F.loc = DECL_SOURCE_LOCATION (d);
      flow_init (F, "Y:" + flow_decl_id (d), DECL_INITIAL (d));
    }
  /* The other names of the functions (weak_alias): they wait in
     alias_pairs until the unit is finished.  */
  std::string al;
  unsigned ix;
  alias_pair *ap;
  FOR_EACH_VEC_SAFE_ELT (alias_pairs, ix, ap)
    if (TREE_CODE (ap->decl) == FUNCTION_DECL && DECL_NAME (ap->decl)
	&& ap->target && TREE_CODE (ap->target) == IDENTIFIER_NODE)
      {
	symtab_node *t = symtab_node::get_for_asmname (ap->target);
	al += "\t.ascii \"n " + flow_decl_id (ap->decl) + " "
	      + (t && t->decl && DECL_NAME (t->decl)
		 ? flow_decl_id (t->decl)
		 : std::string (IDENTIFIER_POINTER (ap->target)))
	      + "\\n\"\n";
      }
  if (F.out.empty () && al.empty ())
    return;
  std::string text = "\t.pushsection .tzd_flow,\"\",@progbits\n";
  text += al;
  if (!F.out.empty ())
    text += std::string ("\t.ascii \"f <init>@") + flow_unit ()
	    + " 0 0 <init> -\\n\"\n";
  for (size_t i = 0; i < F.out.size (); i++)
    text += "\t.ascii \"" + F.out[i] + "\\n\"\n";
  text += "\t.popsection\n";
  symtab->finalize_toplevel_asm (build_string (text.size (), text.c_str ()));
}

const pass_data pass_data_tzd_flow =
{
  GIMPLE_PASS, "tzdflow", OPTGROUP_NONE, TV_NONE,
  PROP_cfg, 0, 0, 0, 0
};

class pass_tzd_flow : public gimple_opt_pass
{
public:
  pass_tzd_flow (gcc::context *ctxt)
    : gimple_opt_pass (pass_data_tzd_flow, ctxt) {}
  bool gate (function *) final override
  {
    return flow_on_p ();
  }
  unsigned int execute (function *) final override;
};

unsigned int
pass_tzd_flow::execute (function *fun)
{
  tree fn = fun->decl;
  /* The compiler's own functions (the start-up records) hold no pointer
     of the program.  */
  if (DECL_ARTIFICIAL (fn) || !DECL_NAME (fn))
    return 0;
  flow F;
  F.calls = 0;
  F.loc = DECL_SOURCE_LOCATION (fn);
  int np = 0;
  for (tree p = DECL_ARGUMENTS (fn); p; p = DECL_CHAIN (p), np++)
    if (flow_type_p (TREE_TYPE (p)))
      F.org[p].insert (F.id ("P" + std::to_string (np)));
  basic_block bb;
  int rounds = 0;
  F.final = false;
  for (;;)
    {
      F.changed = false;
      int k = 0;
      FOR_EACH_BB_FN (bb, fun)
	for (gimple_stmt_iterator gsi = gsi_start_bb (bb); !gsi_end_p (gsi);
	     gsi_next (&gsi))
	  {
	    gimple *s = gsi_stmt (gsi);
	    flow_stmt (F, s, k);
	    if (is_gimple_call (s))
	      k++;
	  }
      if (F.final)
	break;
      /* One more round for the checks, with every origin known.  */
      if (!F.changed || ++rounds >= 64)
	F.final = true;
    }
  /* A local whose address is used: what is put in the variable itself
     is in its memory.  */
  for (std::map<tree, int>::iterator l = F.local.begin ();
       l != F.local.end (); ++l)
    {
      std::map<tree, ids>::iterator i = F.org.find (l->first);
      if (i == F.org.end ())
	continue;
      std::string to = "L" + std::to_string (l->second);
      for (ids::iterator j = i->second.begin (); j != i->second.end (); ++j)
	if (F.names[*j] != to)
	  F.rec ("e " + F.names[*j] + " " + to);
    }
  for (std::map<std::string, std::pair<HOST_WIDE_INT, std::string> >
       ::iterator c = F.checks.begin (); c != F.checks.end (); ++c)
    F.out.push_back ("c " + c->first + " " + c->second.second
		     + (c->second.first >= 0
			? " " + std::to_string ((long) c->second.first)
			: std::string ()));
  for (std::map<std::string, std::string>::iterator w = F.writes.begin ();
       w != F.writes.end (); ++w)
    F.out.push_back ("w " + w->first + " " + w->second);
  if (tzd_new_memory_p (fn))
    F.out.push_back ("m");
  const char *name = IDENTIFIER_POINTER (DECL_NAME (fn));
  const char *tags = tzd_fn_tags (name);
  std::string text = "\t.pushsection .tzd_flow,\"\",@progbits\n";
  text += std::string ("\t.ascii \"f ") + flow_decl_id (fn) + " "
	  + std::to_string (np) + " " + (stdarg_p (TREE_TYPE (fn)) ? "1" : "0")
	  + " " + name + (tags && *tags ? "," : "") + (tags ? tags : "")
	  + " " + flow_where (DECL_SOURCE_LOCATION (fn)) + "\\n\"\n";
  for (size_t i = 0; i < F.out.size (); i++)
    text += "\t.ascii \"" + F.out[i] + "\\n\"\n";
  text += "\t.popsection\n";
  symtab->finalize_toplevel_asm (build_string (text.size (), text.c_str ()));
  return 0;
}

} // anon namespace

/* For the rest of the compiler: are the flow records written?  */
bool
tzd_flow_on_p (void)
{
  return flow_on_p ();
}

/* One more line for the unit's flow records (tzd-parse.cc: the memory
   of the groups, record g).  */
void
tzd_flow_note (const char *line)
{
  if (!flow_on_p ())
    return;
  std::string text = "\t.pushsection .tzd_flow,\"\",@progbits\n\t.ascii \"";
  text += line;
  text += "\\n\"\n\t.popsection\n";
  symtab->finalize_toplevel_asm (build_string (text.size (), text.c_str ()));
}

/* Called when the unit has been read (tzd-decl.cc).  */
void
tzd_flow_statics (void)
{
  if (flow_on_p ())
    flow_statics ();
}

void
tzd_register_passes (void)
{
  opt_pass *p = new pass_tzd_late_wipe (g);
  struct register_pass_info info = { p, "nrv", 1, PASS_POS_INSERT_AFTER };
  register_pass (&info);
  opt_pass *q = new pass_tzd_stack (g);
  struct register_pass_info info2 = { q, "mach", 1, PASS_POS_INSERT_AFTER };
  register_pass (&info2);
  opt_pass *f = new pass_tzd_flow (g);
  struct register_pass_info info3 = { f, "cfg", 1, PASS_POS_INSERT_AFTER };
  register_pass (&info3);
}
