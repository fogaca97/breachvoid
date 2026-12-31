#pragma once

#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

namespace BreachInterfaceAudio
{
    enum class EEvent { Confirm, Open, Close };

    inline void Play(const UObject* Context, EEvent Event)
    {
        const TCHAR* Clip = Event==EEvent::Confirm ? TEXT("Clicks/Click_Wav") :
            Event==EEvent::Open ? TEXT("Tone3/Octave/Tone3A_OctaveUp_Wav") :
            TEXT("Tone3/Octave/Tone3A_OctaveDown_Wav");
        const FString Relative(Clip);
        const FString Path=TEXT("/Game/SciFiUISFX/Wavs/")+Relative+TEXT(".")+FPaths::GetCleanFilename(Relative);
        if (auto* Wave=LoadObject<USoundWave>(nullptr,*Path,nullptr,LOAD_NoWarn))
        {
            UGameplayStatics::PlaySound2D(Context,Wave,Event==EEvent::Confirm ? .25f : .19f,1.f,0.f,nullptr,nullptr,true);
        }
    }
}
