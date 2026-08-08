#include <stdio.h>
#include <string.h>

int main(void)
{
    printf("Hello World\n");
    for (int i = 0; i < 5; ++i)
    {
        printf("count = %d\n", i + 1);
    }
    printf("strlen(\"Hello World\") = %d\n", (int)strlen("Hello World"));
    return 0;
}
