/* TLS 1.3 over socketpairs, several connections at once in threads,
   sharing one server and one client SSL_CTX (task #83 step 5: OpenSSL
   with threads on libd; tests/openssl/run_tls.sh with OSSL_LIBC=libd).
   Each pair is a server thread (SSL_accept) and a client thread
   (SSL_connect) on blocking sockets; every connection sends and checks
   its own message.  Locks, RCU, the provider caches and the hash tables
   of libcrypto are used from all threads at once.  */
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <sys/socket.h>
#include <unistd.h>
#include <openssl/ssl.h>
#include <openssl/evp.h>
#include <openssl/x509.h>
#include <openssl/err.h>

#define PAIRS 4
#define ROUNDS 3

static SSL_CTX *sc, *cc;

struct end { int fd; int id; int ok; };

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

static void *server (void *arg)
{
  struct end *e = arg;
  SSL *s = SSL_new (sc);
  char buf[64], want[32];
  int n;
  snprintf (want, sizeof want, "hello %d", e->id);
  if (s && SSL_set_fd (s, e->fd) && SSL_accept (s) == 1) {
    n = SSL_read (s, buf, sizeof buf - 1);
    if (n == (int) strlen (want) && memcmp (buf, want, n) == 0
        && SSL_write (s, buf, n) == n)
      e->ok = 1;
    SSL_shutdown (s);
  }
  SSL_free (s);
  return NULL;
}

static void *client (void *arg)
{
  struct end *e = arg;
  SSL *s = SSL_new (cc);
  char buf[64], msg[32];
  int n, len;
  len = snprintf (msg, sizeof msg, "hello %d", e->id);
  if (s && SSL_set_fd (s, e->fd) && SSL_set_tlsext_host_name (s, "tzd.test")
      && SSL_connect (s) == 1 && SSL_write (s, msg, len) == len) {
    n = SSL_read (s, buf, sizeof buf - 1);
    if (n == len && memcmp (buf, msg, len) == 0)
      e->ok = 1;
  }
  SSL_free (s);
  return NULL;
}

int main (void)
{
  EVP_PKEY *k = EVP_EC_gen ("P-256");
  X509 *crt;
  int r, i, good = 0;

  if (!k || !(crt = self_signed (k))) {
    printf ("FAIL key/cert\n");
    ERR_print_errors_fp (stdout);
    return 1;
  }
  sc = SSL_CTX_new (TLS_server_method ());
  cc = SSL_CTX_new (TLS_client_method ());
  if (!sc || !cc || !SSL_CTX_use_certificate (sc, crt)
      || !SSL_CTX_use_PrivateKey (sc, k)) {
    printf ("FAIL ctx\n");
    ERR_print_errors_fp (stdout);
    return 1;
  }
  SSL_CTX_set_min_proto_version (sc, TLS1_3_VERSION);
  SSL_CTX_set_min_proto_version (cc, TLS1_3_VERSION);
  SSL_CTX_set_verify (cc, SSL_VERIFY_NONE, NULL);

  for (r = 0; r < ROUNDS; r++) {
    struct end se[PAIRS], ce[PAIRS];
    pthread_t st[PAIRS], ct[PAIRS];
    for (i = 0; i < PAIRS; i++) {
      int sv[2];
      if (socketpair (AF_UNIX, SOCK_STREAM, 0, sv) != 0) {
        printf ("FAIL socketpair\n");
        return 1;
      }
      se[i] = (struct end) { sv[0], r * PAIRS + i, 0 };
      ce[i] = (struct end) { sv[1], r * PAIRS + i, 0 };
      if (pthread_create (&st[i], NULL, server, &se[i]) != 0
          || pthread_create (&ct[i], NULL, client, &ce[i]) != 0) {
        printf ("FAIL pthread_create\n");
        return 1;
      }
    }
    for (i = 0; i < PAIRS; i++) {
      pthread_join (st[i], NULL);
      pthread_join (ct[i], NULL);
      close (se[i].fd);
      close (ce[i].fd);
      good += se[i].ok && ce[i].ok;
    }
  }
  printf ("threads: %d of %d TLS connections ok (%d at a time)\n",
          good, ROUNDS * PAIRS, PAIRS);
  if (good != ROUNDS * PAIRS)
    ERR_print_errors_fp (stdout);
  SSL_CTX_free (cc); SSL_CTX_free (sc);
  X509_free (crt); EVP_PKEY_free (k);
  return good == ROUNDS * PAIRS ? 0 : 1;
}
