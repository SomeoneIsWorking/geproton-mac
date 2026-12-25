/* Crashes. The program must end by itself, with no dialog waiting for an answer. */
int main(void)
{
    *(volatile int *)4 = 1;
    return 0;
}
