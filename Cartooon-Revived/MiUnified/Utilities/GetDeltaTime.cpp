#include "GetDeltaTime.h"
#include <Windows.h>

float GetNowTime()
{
    static DWORD startTime = timeGetTime(); // ‹N“®‚Ì‚ğ‹L˜^ (‰‰ñ‚Ì‚İÀs)
    DWORD currentTime = timeGetTime();
    return (float)(currentTime - startTime) / 1000.0f; // ƒ~ƒŠ•b‚ğ•b‚É•ÏŠ·
}