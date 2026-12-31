// The build of a packed game leaves the folder Tests out. This takes the sessions (Tests/TTSessionTest.cpp) into a packed DEVELOPMENT game, because some faults
// only exist there: memory is cleared by other rules than in the editor. Scripts/sessions.ps1 -Packed plays them. A released game has no tests.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if !WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Tests/TTSessionTest.cpp"
#endif
