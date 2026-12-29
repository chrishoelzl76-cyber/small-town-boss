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

bool ASTBAudio::GenerateSynth(const FString& Name, TArray<uint8>& Out)
{
	// Sprachdateien (v0_...) nicht synthetisieren, nur Soundeffekte und Franzis Gesang
	if (Name.StartsWith(TEXT("v")) && Name.Contains(TEXT("_")))
	{
		return false;
	}
	const int32 Rate = 22050;
	auto WriteSamples = [&](float Duration, TFunctionRef<float(float)> SampleFn)
	{
		const int32 Count = FMath::Max(1, static_cast<int32>(Duration * Rate));
		Out.SetNumUninitialized(Count * 2);
		for (int32 i = 0; i < Count; ++i)
		{
			const float T = static_cast<float>(i) / Rate;
			const float Val = FMath::Clamp(SampleFn(T), -1.f, 1.f);
			const int16 Sample = static_cast<int16>(Val * 26000.f);
			Out[i * 2] = static_cast<uint8>(Sample & 0xFF);
			Out[i * 2 + 1] = static_cast<uint8>((Sample >> 8) & 0xFF);
		}
	};

	if (Name == TEXT("hupe") || Name == TEXT("hupe3"))
	{
		const bool bThree = (Name == TEXT("hupe3"));
		WriteSamples(bThree ? 0.65f : 0.42f, [bThree](float T)
		{
			const float Env = FMath::Min(1.f, T * 35.f) * FMath::Clamp((bThree ? 0.65f : 0.42f - T) * 18.f, 0.f, 1.f);
			float F1 = 330.f, F2 = 415.f;
			if (bThree)
			{
				if (T < 0.20f) { F1 = 392.f; F2 = 494.f; }
				else if (T < 0.40f) { F1 = 440.f; F2 = 554.f; }
				else { F1 = 523.f; F2 = 659.f; }
			}
			const float S = 0.5f * FMath::Sin(2.f * PI * F1 * T) + 0.35f * FMath::Sin(2.f * PI * F2 * T) + 0.15f * FMath::Sin(4.f * PI * F1 * T);
			return S * Env * 0.7f;
		});
		return true;
	}
	if (Name == TEXT("klingel"))
	{
		WriteSamples(0.55f, [](float T)
		{
			const float Env = FMath::Exp(-T * 6.5f);
			return (0.65f * FMath::Sin(2.f * PI * 1320.f * T) + 0.35f * FMath::Sin(2.f * PI * 2640.f * T)) * Env * 0.75f;
		});
		return true;
	}
	if (Name == TEXT("piep"))
	{
		WriteSamples(0.16f, [](float T)
		{
			const float Env = FMath::Min(1.f, T * 60.f) * FMath::Clamp((0.16f - T) * 50.f, 0.f, 1.f);
			return FMath::Sin(2.f * PI * 1760.f * T) * Env * 0.6f;
		});
		return true;
	}
	if (Name == TEXT("muenze"))
	{
		WriteSamples(0.28f, [](float T)
		{
			const float Env = FMath::Exp(-T * 14.f);
			return (0.55f * FMath::Sin(2.f * PI * 2200.f * T) + 0.45f * FMath::Sin(2.f * PI * 3310.f * T)) * Env * 0.65f;
		});
		return true;
	}
	if (Name == TEXT("tuer"))
	{
		WriteSamples(0.45f, [](float T)
		{
			const float Env = FMath::Sin(PI * FMath::Clamp(T / 0.45f, 0.f, 1.f));
			const float Hiss = FMath::Sin(2.f * PI * 180.f * T + 3.f * FMath::Sin(2.f * PI * 47.f * T));
			return Hiss * Env * 0.35f;
		});
		return true;
	}
	if (Name == TEXT("goass"))
	{
		WriteSamples(0.65f, [](float T)
		{
			const float Env = FMath::Min(1.f, T * 20.f) * FMath::Clamp((0.65f - T) * 10.f, 0.f, 1.f);
			const float Vibrato = 1.f + 0.08f * FMath::Sin(2.f * PI * 14.f * T);
			const float Base = 310.f * Vibrato;
			const float S = 0.5f * FMath::Sin(2.f * PI * Base * T) + 0.35f * FMath::Sin(4.f * PI * Base * T) + 0.15f * FMath::Sin(6.f * PI * Base * T);
			return S * Env * 0.6f;
		});
		return true;
	}
	if (Name == TEXT("motor"))
	{
		WriteSamples(1.0f, [](float T)
		{
			return (0.6f * FMath::Sin(2.f * PI * 55.f * T) + 0.3f * FMath::Sin(2.f * PI * 110.f * T) + 0.1f * FMath::Sin(2.f * PI * 165.f * T)) * 0.35f;
		});
		return true;
	}
	if (Name == TEXT("franzi_lied"))
	{
		// Fröhliche Austropop/Schlager-Melodie (8 Takte / Noten, 2.4 Sekunden)
		const float Notes[8] = { 261.6f, 329.6f, 392.0f, 440.0f, 392.0f, 329.6f, 349.2f, 392.0f };
		WriteSamples(2.4f, [&Notes](float T)
		{
			const int32 Step = FMath::Clamp(static_cast<int32>(T / 0.30f), 0, 7);
			const float LocalT = FMath::Fmod(T, 0.30f);
			const float Env = FMath::Min(1.f, LocalT * 30.f) * FMath::Clamp((0.30f - LocalT) * 18.f, 0.f, 1.f);
			const float Vibrato = 1.f + 0.015f * FMath::Sin(2.f * PI * 6.5f * T);
			const float Freq = Notes[Step] * Vibrato;
			const float Voice = 0.6f * FMath::Sin(2.f * PI * Freq * T) + 0.25f * FMath::Sin(4.f * PI * Freq * T) + 0.15f * FMath::Sin(6.f * PI * Freq * T);
			return Voice * Env * 0.65f;
		});
		return true;
	}
	return false;
}

bool ASTBAudio::Load(const FString& Name, TArray<uint8>& Out)
{
	const FString Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("Audio"), Name + TEXT(".wav"));
	TArray<uint8> File;
	if (!FFileHelper::LoadFileToArray(File, *Path) || File.Num() <= 44)
	{
		return GenerateSynth(Name, Out);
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
		VoiceNow = 0;
		for (int32 i = 1; i < Next.Len() && Next[i] >= TEXT('0') && Next[i] <= TEXT('9'); ++i)
		{
			VoiceNow = VoiceNow * 10 + (Next[i] - TEXT('0'));
		}
		Play(Voice, Next, 1.6f);
	}
}
