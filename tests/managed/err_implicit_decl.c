/* A call to an undeclared function is an error: the guessed int ()
   ABI would pass no return record for a function that returns a
   managed pointer.  */
int main(void)
{
  char d[] = "x";
  return !undeclared_fn(d);
}
