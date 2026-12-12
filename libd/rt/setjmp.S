/* libd (task #83): setjmp/longjmp and sigsetjmp/siglongjmp for Managed C
   callers (x86-64).

   A Managed C caller passes the jmp_buf as a managed pointer: a 24-byte
   record {addr, base, size} in memory, so in the callee it is at 8(%rsp)
   (addr), 16(%rsp) (base), 24(%rsp) (size), and the next integer argument
   (longjmp's value, sigsetjmp's savemask) is in %edi.  The record is
   checked before use: the 200 bytes of musl's struct __jmp_buf_tag must
   lie inside its bounds, else the bounds trap.

   jmp_buf layout (musl): __jb[8] (rbx rbp r12 r13 r14 r15 rsp rip),
   __fl at 64 (1 when a signal mask was saved), __ss[16] at 72.

   Known gap (task #26): the frames longjmp skips are not wiped by the
   two-phase destruction of their locals.  */

#define JB_SIZE 200

	.text

/* %rdi = addr from the record at 8(%rsp) after the bounds check.  */
.macro TAKE_JMPBUF
	mov 8(%rsp),%rdi
	mov %rdi,%rax
	sub 16(%rsp),%rax		/* offset of addr in the object */
	jb 9f				/* below base */
	add $JB_SIZE,%rax
	jc 9f
	cmp 24(%rsp),%rax		/* offset + 200 > size */
	ja 9f
.endm

.macro SAVE_REGS
	mov %rbx,(%rdi)
	mov %rbp,8(%rdi)
	mov %r12,16(%rdi)
	mov %r13,24(%rdi)
	mov %r14,32(%rdi)
	mov %r15,40(%rdi)
	lea 8(%rsp),%rdx		/* the caller's rsp after the return */
	mov %rdx,48(%rdi)
	mov (%rsp),%rdx			/* the return address */
	mov %rdx,56(%rdi)
	xor %eax,%eax
	ret
.endm

	.globl setjmp, _setjmp, __setjmp
	.type setjmp,@function
	.type _setjmp,@function
	.type __setjmp,@function
setjmp:
_setjmp:
__setjmp:
	TAKE_JMPBUF
	SAVE_REGS
9:	jmp __tzd_jmpbuf_bad

	.globl longjmp, _longjmp
	.type longjmp,@function
	.type _longjmp,@function
longjmp:
_longjmp:
	mov %edi,%esi
	TAKE_JMPBUF
.Ljump:
	xor %eax,%eax
	cmp $1,%esi			/* val 0 returns 1 */
	adc %esi,%eax
	mov (%rdi),%rbx
	mov 8(%rdi),%rbp
	mov 16(%rdi),%r12
	mov 24(%rdi),%r13
	mov 32(%rdi),%r14
	mov 40(%rdi),%r15
	mov 48(%rdi),%rsp
	jmp *56(%rdi)
9:	jmp __tzd_jmpbuf_bad

/* sigsetjmp(env, savemask): with savemask the current signal mask goes to
   __ss (rt_sigprocmask(SIG_BLOCK, NULL, &__ss, 8)) and __fl = 1.  */
	.globl sigsetjmp, __sigsetjmp
	.type sigsetjmp,@function
	.type __sigsetjmp,@function
sigsetjmp:
__sigsetjmp:
	mov %edi,%esi
	TAKE_JMPBUF
	movq $0,64(%rdi)
	test %esi,%esi
	jz 1f
	movq $1,64(%rdi)
	push %rdi
	lea 72(%rdi),%rdx		/* oldset */
	xor %esi,%esi			/* set = NULL */
	xor %edi,%edi			/* SIG_BLOCK */
	mov $8,%r10d			/* _NSIG/8 */
	mov $14,%eax			/* rt_sigprocmask */
	syscall
	pop %rdi
1:	SAVE_REGS
9:	jmp __tzd_jmpbuf_bad

/* siglongjmp(env, val): restores the saved mask first, if one was saved.  */
	.globl siglongjmp
	.type siglongjmp,@function
siglongjmp:
	mov %edi,%esi
	TAKE_JMPBUF
	cmpq $0,64(%rdi)
	je .Ljump
	push %rdi
	push %rsi
	lea 72(%rdi),%rsi		/* set */
	mov $2,%edi			/* SIG_SETMASK */
	xor %edx,%edx			/* oldset = NULL */
	mov $8,%r10d
	mov $14,%eax
	syscall
	pop %rsi
	pop %rdi
	jmp .Ljump
9:	jmp __tzd_jmpbuf_bad

	.section .note.GNU-stack,"",@progbits
