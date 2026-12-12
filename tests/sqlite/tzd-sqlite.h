/* TzD directives for building SQLite 3.54.1, force-included
   (build_tzd.sh).

   whole_member: the member is the start of a run of members that one
   memset clears up to the end of the structure, so its address keeps
   the bounds of the whole structure:
   - PgHdr.pDirty: memset(&pPgHdr->pDirty, 0, sizeof(PgHdr) - offsetof(PgHdr,pDirty))
   - Vdbe.aOp:     memset(&p->aOp, 0, sizeof(Vdbe) - offsetof(Vdbe,aOp))
   - WhereInfo.nOBSat: memset(&pWInfo->nOBSat, 0, offsetof(WhereInfo,sWC) - offsetof(WhereInfo,nOBSat))
   - WhereTerm.eOperator: memset(&pTerm->eOperator, 0, sizeof(WhereTerm) - offsetof(WhereTerm,eOperator))
   - Fts5Cursor.ePlan: memset(&pCsr->ePlan, 0, sizeof(Fts5Cursor) - ...)

   whole_member on an array member: the array is declared with a
   nominal size and the structure is allocated larger (the memory
   journal's chunks are allocated with the chunk size):
   - FileChunk.zChunk: u8 zChunk[8], allocated as fileChunkSize(nChunkSize)  */
// @tzd member=PgHdr.pDirty group=pcache_hdr writer=pagerWalFrames,pcacheFetchFinishWithInit onetime=memset reach=end
// @tzd member=Vdbe.aOp group=vdbe_init writer=sqlite3VdbeCreate onetime=memset reach=end
// @tzd member=WhereInfo.nOBSat group=where_init writer=sqlite3WhereBegin onetime=memset reach=end
// @tzd member=WhereTerm.eOperator group=where_term_init writer=whereClauseInsert onetime=memset reach=end
// @tzd member=Fts5Cursor.ePlan group=fts5_cursor_reset writer=fts5FilterMethod,fts5FreeCursorComponents onetime=memset reach=end
// @tzd member=FileChunk.zChunk group=memjrnl_chunk writer=memjrnlCreateFile,memjrnlRead,memjrnlWrite onetime=memcpy reach=alloc
/* Trailing arrays declared [1] in shell.c (task #116): the struct is
   allocated with room for more elements.
   - qrfEQPGraphRow.zText: "Text to display for this row"
   - IdxRemCtx.aSlot: sizeof(IdxRemCtx) + sizeof(struct IdxRemSlot)*nSlot  */
// @tzd member=qrfEQPGraphRow.zText group=qrf_eqp_row writer=qrfEqpAppend,qrfEqpRender,qrfEqpRenderLevel onetime=sqlite3_str_appendf,sqlite3_str_vappendf,sqlite3_str_append,sqlite3StrAppend64,enlargeAndAppend,strlen,memcpy reach=alloc
// @tzd member=IdxRemCtx.aSlot group=idx_rem_slots writer=idxPopulateStat1,idxRemFunc reach=alloc
/* A base struct as the first member: the code hands out the address of
   the base and casts it back to the derived type (task #116).
   - virtual-table cursors: *ppCursor = &pCur->base
   - Fts5FullTable.p (Fts5Table), Fts5Global.api (fts5_api)
   The writers are the functions that form the address and those that
   cast it back.  jsonEachClose frees its cursor through the base pointer
   (sqlite3DbFree(p->db, cur)): the release functions below it
   (sqlite3DbFreeNN, sqlite3_free, sqlite3MallocSize, sqlite3MemSize,
   sqlite3MemFree) are
   general functions, onetime: they hold the group only in that call.  */
// @tzd member=JsonEachCursor.base group=vtab_cursor writer=jsonEachOpen,pragmaVtabOpen,completionOpen,fsdirOpen,seriesOpen,jsonEachClose,jsonEachColumn,jsonEachEof,jsonEachFilter,jsonEachMalformedInput,jsonEachNext,jsonEachRowid,pragmaVtabClose,pragmaVtabColumn,pragmaVtabEof,pragmaVtabFilter,pragmaVtabNext,pragmaVtabRowid,completionClose,completionColumn,completionEof,completionFilter,completionNext,completionRowid,fsdirClose,fsdirColumn,fsdirEof,fsdirFilter,fsdirNext,fsdirRowid,seriesClose,seriesColumn,seriesEof,seriesFilter,seriesNext,seriesRowid onetime=sqlite3DbFree,sqlite3DbFreeNN,sqlite3_free,sqlite3MallocSize,sqlite3MemSize,sqlite3MemFree reach=end
// @tzd member=PragmaVtabCursor.base group=vtab_cursor reach=end
// @tzd member=completion_cursor.base group=vtab_cursor reach=end
// @tzd member=fsdir_cursor.base group=vtab_cursor reach=end
// @tzd member=series_cursor.base group=vtab_cursor reach=end
// @tzd member=Fts5FullTable.p group=fts5_table writer=fts5ReleaseMethod,fts5SpecialInsert,fts5SyncMethod,sqlite3Fts5FlushToDisk reach=end
// @tzd member=Fts5Global.api group=fts5_api writer=fts5Fts5Func,fts5Init,fts5CreateAux,fts5CreateTokenizer,fts5CreateTokenizer_v2,fts5FindTokenizer,fts5FindTokenizer_v2 reach=end

/* Local unions with no type name, named by FUNCTION:VARIABLE (task #116):
   a struct and the byte space it is laid over.  */
// @tzd member=sqlite3ResolveSelfReference:uSrc.sSrc group=fake_srclist writer=sqlite3ResolveSelfReference,lookupName onetime=memset reach=end
// @tzd member=sqlite3Fts5IndexReinit:uFts.sFts group=fts5_reinit writer=sqlite3Fts5IndexReinit onetime=memset reach=end
