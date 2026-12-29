//
// Runs all driver unit tests. This is the post-build step of the project, so a non-zero exit code fails the build
//

#include <stdio.h>

#include "test.h"

static const CHAR *currentTest = NULL;
static size_t currentFailures = 0;

VOID TestFail(const CHAR *file, int line, const CHAR *condition)
{
    printf("%s(%d): error ATFTEST: %s: %s\n", file, line, currentTest, condition);
    currentFailures++;
}

struct in_addr TestMakeIp(UINT8 a, UINT8 b, UINT8 c, UINT8 d)
{
    struct in_addr ip;
    ip.S_un.S_addr = ((ULONG)a << 24) | ((ULONG)b << 16) | ((ULONG)c << 8) | (ULONG)d;

    return ip;
}

//
// Returns the number of failed tests
//
static size_t RunTests(const TEST_CASE *tests, size_t *numOfTests)
{
    size_t failedTests = 0;

    for (const TEST_CASE *test = tests; test->function != NULL; test++) {
        currentTest = test->name;
        currentFailures = 0;
        ShimReset();

        test->function();

        // No test may leak or corrupt pool memory
        CHECK(ShimGetLiveAllocations() == 0);
        CHECK(ShimGetPoolErrors() == 0);

        if (currentFailures != 0) {
            failedTests++;
        }

        (*numOfTests)++;
    }

    return failedTests;
}

int main(void)
{
    // A crash must fail the build, not stop it with a dialog
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);

    // Keep the output if a test crashes
    setvbuf(stdout, NULL, _IONBF, 0);

    size_t numOfTests = 0;
    size_t failedTests = 0;

    failedTests += RunTests(memTests, &numOfTests);
    failedTests += RunTests(ipv4TrieTests, &numOfTests);
    failedTests += RunTests(configTests, &numOfTests);
    failedTests += RunTests(filterTests, &numOfTests);

    printf("Driver unit tests: %zu passed, %zu failed\n", numOfTests - failedTests, failedTests);

    if (failedTests != 0) {
        return 1;
    }

    return 0;
}

//EOF
