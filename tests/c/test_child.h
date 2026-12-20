// Child-process reruns of a test executable with one environment variable set.
//
// Some tests read a setting once per process (OTI_SS_TABLE_CACHE_MB, OTI_DENSE_MAX_MB), so they rerun
// their own executable with the variable set. POSIX builds a "VAR=value 'self' flag" shell command for
// system(); cmd.exe does not understand that, so on Windows the variable is set in this process's
// environment (which the child inherits) and the child is started with _spawnl.

#ifndef OTI_TESTS_C_TEST_CHILD_H
#define OTI_TESTS_C_TEST_CHILD_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <process.h>
#endif


// *******************************************************************************************************
/* Runs `self flag` as a child process with var=value in its environment. Returns 0 when the child ran
   and exited with status 0, nonzero otherwise (also when self cannot be passed safely). */
static int run_child(const char* var, const char* value, const char* self, const char* flag){

    char buffer[4096];
    int rc;

    if (self == NULL || strlen(self) > 3000 || strchr(self, '\'') != NULL || strchr(self, '"') != NULL){
        return -1;
    }

    fflush(stdout);
    fflush(stderr);

#if defined(_WIN32)
    // The child's command line is rebuilt from the arguments, so a path with spaces is quoted.
    snprintf(buffer, sizeof(buffer), "\"%s\"", self);

    if (_putenv_s(var, value) != 0){
        return -1;
    }

    rc = (int)_spawnl(_P_WAIT, self, buffer, flag, NULL);

    _putenv_s(var, "");   // An empty value removes the variable again.
#else
    snprintf(buffer, sizeof(buffer), "%s=%s '%s' %s", var, value, self, flag);
    rc = system(buffer);
#endif

    return rc;

}
// -------------------------------------------------------------------------------------------------------

#endif
