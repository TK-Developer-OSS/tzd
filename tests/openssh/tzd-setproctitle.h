/* Force-included for openbsd-compat/setproctitle.c only (build_tzd.sh).
   Its SPT_REUSEARGV code writes the title over the argv strings and the
   environment strings behind them: the kernel's argument block as one
   object.  */
#pragma tzd arg_block
