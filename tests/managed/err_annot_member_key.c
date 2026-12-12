/* An unknown key on a member is an error.  */
struct s {
    // @tzd wide
    int a;
    int b;
};
int main(void) { struct s x = { 0, 0 }; return x.a; }
