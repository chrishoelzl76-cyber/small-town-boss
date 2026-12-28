#include "STBAudio.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundWaveProcedural.h"

namespace
{
	const int32 BytesPerSecond = 22050 * 2;
}

ASTBAudio::ASTBAudio()
{
	PrimaryActorTick.bCanEverTick = true;
	Comps.Init(nullptr, ChannelCount);
	Waves.Init(nullptr, ChannelCount);
	Data.SetNum(ChannelCount);
	Left.Init(0.f, ChannelCount);
	Loops.Init(false, ChannelCount);
	Loud.Init(1.f, ChannelCount);
}

bool ASTBAudio::Load(const FString& Name, TArray<uint8>& Out)
{
	const FString Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("Audio"), Name + TEXT(".wav"));
	TArray<uint8> File;
	if (!FFileHelper::LoadFileToArray(File, *Path) || File.Num() <= 44)
	{
		UE_LOG(LogTemp, Warning, TEXT("Tondatei fehlt: %s"), *Path);
		return false;
	}
	Out.Reset();
	Out.Append(File.GetData() + 44, (File.Num() - 44) & ~1);
	return true;
}

void ASTBAudio::Play(EChannel Channel, const FString& Name, float Volume, bool bLoop)
{
	Stop(Channel);
	if (!Load(Name, Data[Channel]))
	{
		return;
	}
	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
	Wave->SetSampleRate(22050);
	Wave->NumChannels = 1;
	Wave->Duration = INDEFINITELY_LOOPING_DURATION;
	Wave->SoundGroup = SOUNDGROUP_Default;
	Wave->bLooping = false;
	Wave->QueueAudio(Data[Channel].GetData(), Data[Channel].Num());
	Waves[Channel] = Wave;
	Loops[Channel] = bLoop;
	Left[Channel] = Data[Channel].Num() / float(BytesPerSecond) + 0.25f;
	Loud[Channel] = Volume;
	// nie ganz 0, sonst startet der Ton gar nicht und Szenen laufen ohne Länge
	Comps[Channel] = UGameplayStatics::SpawnSound2D(this, Wave, FMath::Max(0.001f, Volume * Master), 1.f, 0.f, nullptr, false, false);
}

void ASTBAudio::Stop(EChannel Channel)
{
	if (Comps[Channel])
	{
		Comps[Channel]->Stop();
		Comps[Channel]->DestroyComponent();
	}
	Comps[Channel] = nullptr;
	Waves[Channel] = nullptr;
	Left[Channel] = 0.f;
	Loops[Channel] = false;
}

void ASTBAudio::SetVolume(EChannel Channel, float Volume)
{
	Loud[Channel] = Volume;
	if (Comps[Channel])
	{
		Comps[Channel]->SetVolumeMultiplier(FMath::Max(0.001f, Volume * Master));
	}
}

void ASTBAudio::SetMaster(float Volume)
{
	Master = Volume;
	for (int32 i = 0; i < ChannelCount; ++i)
	{
		SetVolume(static_cast<EChannel>(i), Loud[i]);
	}
}

void ASTBAudio::SetPitch(EChannel Channel, float Pitch)
{
	if (Comps[Channel])
	{
		Comps[Channel]->SetPitchMultiplier(Pitch);
	}
}

bool ASTBAudio::IsPlaying(EChannel Channel) const
{
	return Comps[Channel] != nullptr;
}

FString ASTBAudio::FileName(int32 VoiceId, const FString& Text)
{
	// Der Dateiname ergibt sich aus dem Satz selbst.
	uint32 Hash = 2166136261u;
	for (int32 i = 0; i < Text.Len(); ++i)
	{
		Hash = (Hash ^ static_cast<uint32>(Text[i])) * 16777619u;
	}
	return FString::Printf(TEXT("v%d_%08x"), VoiceId, Hash);
}

float ASTBAudio::Say(int32 VoiceId, const FString& Text)
{
	const FString Name = FileName(VoiceId, Text);
	TArray<uint8> Bytes;
	if (!Load(Name, Bytes))
	{
		return 0.f;
	}
	if (Queue.Num() < 2)
	{
		Queue.Add(Name);
	}
	return Bytes.Num() / float(BytesPerSecond);
}

float ASTBAudio::SayOn(EChannel Channel, int32 VoiceId, const FString& Text, float Volume)
{
	Play(Channel, FileName(VoiceId, Text), Volume);
	return Comps[Channel] ? Data[Channel].Num() / float(BytesPerSecond) : 0.f;
}

void ASTBAudio::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	for (int32 i = 0; i < ChannelCount; ++i)
	{
		if (!Comps[i])
		{
			continue;
		}
		if (Loops[i])
		{
			// Schleife: rechtzeitig nachfüllen
			if (Waves[i] && Waves[i]->GetAvailableAudioByteCount() < BytesPerSecond)
			{
				Waves[i]->QueueAudio(Data[i].GetData(), Data[i].Num());
			}
		}
		else if ((Left[i] -= DeltaSeconds) <= 0.f)
		{
			Stop(static_cast<EChannel>(i));
		}
	}
	if (!Comps[Voice] && Queue.Num() > 0)
	{
		const FString Next = Queue[0];
		Queue.RemoveAt(0);
		// Dateiname v{Stimme}_...: daraus wissen wir, wessen Mund sich bewegen muss
		VoiceNow = 0;
		for (int32 i = 1; i < Next.Len() && Next[i] >= TEXT('0') && Next[i] <= TEXT('9'); ++i)
		{
			VoiceNow = VoiceNow * 10 + (Next[i] - TEXT('0'));
		}
		Play(Voice, Next, 1.6f);
	}
}
