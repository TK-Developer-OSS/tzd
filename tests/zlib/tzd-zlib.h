/* TzD directives for building zlib 1.3.1 (task #83), force-included in
   every file of the TzD zlib build (tests/zlib/build_tzd.sh).

   - lazy_pointer z_stream_s.next_in: deflateSetDictionary (deflate.c)
     saves strm->next_in, points it at the dictionary for its own reads,
     and restores the saved value.  Callers set next_in only afterwards
     (zlib's own test/example.c does), so the save reads a member never
     set.  That read gives a pointer with no bounds instead of trapping;
     any access through it still traps.  */
#pragma tzd lazy_pointer z_stream_s.next_in
