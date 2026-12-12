/* A generic void(*)(void) made a function pointer with a managed pointer
   parameter past its own (empty) list: a call would take the pointer from
   whatever the registers hold.  Must go through __tzd_fncast (seen in
   OpenSSL's ssl3_callback_ctrl, `(ossl_msg_cb)fp`).  */
typedef void (*cb_t)(int, const void *, unsigned long, void *);
static cb_t keep;
void set(void (*fp)(void)) { keep = (cb_t)fp; }
int main(void) { return 0; }
