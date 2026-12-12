/* A TLS 1.3 handshake and one message each way between a client and a
   server inside one process, over an in-memory BIO pair, using the
   TzD-compiled libssl + libcrypto (task #59/#61; tests/openssl/run_tls.sh).
   The servername and message callbacks are set through
   SSL_CTX_callback_ctrl, so they travel as void(*)(void) and are recovered
   with __tzd_fncast (patches/0003): the #22 path is exercised for real.  */
#include <stdio.h>
#include <string.h>
#include <openssl/ssl.h>
#include <openssl/evp.h>
#include <openssl/x509.h>
#include <openssl/err.h>

static int sni_seen, msgs_seen;

static int on_sni (SSL *s, int *al, void *arg)
{
  const char *n = SSL_get_servername (s, TLSEXT_NAMETYPE_host_name);
  (void) al; (void) arg;
  if (n && strcmp (n, "tzd.test") == 0)
    sni_seen = 1;
  return SSL_TLSEXT_ERR_OK;
}

static void on_msg (int write_p, int version, int content_type,
                    const void *buf, size_t len, SSL *ssl, void *arg)
{
  (void) write_p; (void) version; (void) content_type;
  (void) buf; (void) len; (void) ssl; (void) arg;
  msgs_seen++;
}

static X509 *self_signed (EVP_PKEY *k)
{
  X509 *x = X509_new ();
  X509_NAME *nm;
  if (!x)
    return NULL;
  ASN1_INTEGER_set (X509_get_serialNumber (x), 1);
  X509_gmtime_adj (X509_getm_notBefore (x), 0);
  X509_gmtime_adj (X509_getm_notAfter (x), 3600);
  X509_set_pubkey (x, k);
  nm = X509_get_subject_name (x);
  X509_NAME_add_entry_by_txt (nm, "CN", MBSTRING_ASC,
                              (const unsigned char *) "tzd.test", -1, -1, 0);
  X509_set_issuer_name (x, nm);
  if (!X509_sign (x, k, EVP_sha256 ())) {
    X509_free (x);
    return NULL;
  }
  return x;
}

static int fail (const char *what)
{
  printf ("FAIL %s\n", what);
  ERR_print_errors_fp (stdout);
  return 1;
}

int main (void)
{
  EVP_PKEY *k = EVP_EC_gen ("P-256");
  X509 *crt;
  SSL_CTX *sc, *cc;
  SSL *srv, *cli;
  BIO *bs, *bc;
  char buf[64];
  int i, n, done_s = 0, done_c = 0;

  if (!k || !(crt = self_signed (k)))
    return fail ("key/cert");
  sc = SSL_CTX_new (TLS_server_method ());
  cc = SSL_CTX_new (TLS_client_method ());
  if (!sc || !cc)
    return fail ("ctx");
  SSL_CTX_set_min_proto_version (sc, TLS1_3_VERSION);
  SSL_CTX_set_min_proto_version (cc, TLS1_3_VERSION);
  if (!SSL_CTX_use_certificate (sc, crt) || !SSL_CTX_use_PrivateKey (sc, k))
    return fail ("use cert");
  SSL_CTX_set_tlsext_servername_callback (sc, on_sni);
  SSL_CTX_set_msg_callback (cc, on_msg);
  SSL_CTX_set_verify (cc, SSL_VERIFY_NONE, NULL);

  srv = SSL_new (sc);
  cli = SSL_new (cc);
  if (!srv || !cli || !BIO_new_bio_pair (&bs, 0, &bc, 0))
    return fail ("ssl/bio");
  SSL_set_bio (srv, bs, bs);
  SSL_set_bio (cli, bc, bc);
  SSL_set_accept_state (srv);
  SSL_set_connect_state (cli);
  SSL_set_tlsext_host_name (cli, "tzd.test");

  for (i = 0; i < 100 && !(done_s && done_c); i++) {
    if (!done_c) {
      int r = SSL_do_handshake (cli);
      if (r == 1)
        done_c = 1;
      else if (SSL_get_error (cli, r) != SSL_ERROR_WANT_READ)
        return fail ("client handshake");
    }
    if (!done_s) {
      int r = SSL_do_handshake (srv);
      if (r == 1)
        done_s = 1;
      else if (SSL_get_error (srv, r) != SSL_ERROR_WANT_READ)
        return fail ("server handshake");
    }
  }
  if (!(done_s && done_c))
    return fail ("handshake did not finish");

  if (SSL_write (cli, "ping", 4) != 4)
    return fail ("client write");
  n = SSL_read (srv, buf, sizeof buf - 1);
  if (n != 4 || memcmp (buf, "ping", 4) != 0)
    return fail ("server read");
  if (SSL_write (srv, "pong", 4) != 4)
    return fail ("server write");
  n = SSL_read (cli, buf, sizeof buf - 1);
  if (n != 4 || memcmp (buf, "pong", 4) != 0)
    return fail ("client read");

  printf ("%s %s sni=%d msgcb=%s ping/pong ok\n", SSL_get_version (cli),
          SSL_get_cipher (cli), sni_seen, msgs_seen > 0 ? "yes" : "no");
  SSL_free (cli); SSL_free (srv);
  SSL_CTX_free (cc); SSL_CTX_free (sc);
  X509_free (crt); EVP_PKEY_free (k);
  return sni_seen && msgs_seen > 0 ? 0 : 1;
}
