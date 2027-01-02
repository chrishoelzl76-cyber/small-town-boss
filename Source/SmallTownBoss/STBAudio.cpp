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
	if (Name == TEXT("sirene"))
	{
		// Samstag-Probealarm: Motorsirene läuft an, 15 Sekunden Dauerton, läuft aus
		WriteSamples(19.5f, [](float T)
		{
			const float Low = 90.f, High = 420.f, Tau = 0.9f, Stop = 15.f, Fall = 72.f;
			auto Turns = [=](float X) { return High * X + (Low - High) * Tau * (1.f - FMath::Exp(-X / Tau)); };
			const float D = T - Stop;
			const float Cycles = T < Stop ? Turns(T) : Turns(Stop) + High * D - 0.5f * Fall * D * D;
			const float Env = FMath::Min(1.f, T * 1.2f) * (T < Stop ? 1.f : FMath::Clamp(1.f - D / 4.5f, 0.f, 1.f));
			const float P = 2.f * PI * Cycles;
			const float S = 0.5f * FMath::Sin(P) + 0.24f * FMath::Sin(2.f * P) + 0.16f * FMath::Sin(3.f * P) + 0.1f * FMath::Sin(5.f * P) + 0.12f * FMath::Sin(P * 1.189f);
			return S * Env * 0.46f;
		});
		return true;
	}
	if (Name == TEXT("glocken"))
	{
		// Geläut mit zwei Bronzeglocken: Schlagton, kleine Terz, Quint, Oktave und langer Nachhall
		WriteSamples(11.f, [](float T)
		{
			static const float Ratio[7] = { 0.5f, 1.f, 1.19f, 1.5f, 2.f, 2.66f, 3.01f };
			static const float Level[7] = { 0.4f, 0.8f, 0.5f, 0.25f, 0.6f, 0.2f, 0.12f };
			static const float Decay[7] = { 0.35f, 0.75f, 0.9f, 1.4f, 1.2f, 2.2f, 2.8f };
			float OutS = 0.f;
			for (int32 k = 0; k < 9; ++k)
			{
				const float Dt = T - k * 0.95f;
				if (Dt < 0.f) { break; }
				const float F = (k % 2 == 0) ? 262.f : 329.6f;
				for (int32 p = 0; p < 7; ++p)
				{
					OutS += Level[p] * FMath::Exp(-Dt * Decay[p]) * FMath::Sin(2.f * PI * F * Ratio[p] * Dt) * FMath::Min(1.f, Dt * 300.f);
				}
			}
			return FMath::Clamp(OutS * 0.17f, -1.f, 1.f) * FMath::Clamp((11.f - T) * 0.8f, 0.f, 1.f);
		});
		return true;
	}
	if (Name == TEXT("martinshorn") || Name == TEXT("martinshorn_polizei"))
	{
		// Folgetonhorn mit zwei Tönen im Quartabstand; die Polizei klingt höher als die Feuerwehr
		const float Base = Name == TEXT("martinshorn") ? 410.f : 450.f;
		WriteSamples(6.f, [Base](float T)
		{
			const float Step = FMath::Fmod(T, 0.75f);
			const float F = (static_cast<int32>(T / 0.75f) % 2 == 0) ? Base : Base * 4.f / 3.f;
			const float Env = FMath::Min(1.f, Step * 40.f) * FMath::Clamp((0.75f - Step) * 30.f, 0.f, 1.f);
			float S = 0.f;
			for (int32 h = 1; h <= 6; ++h)
			{
				S += (FMath::Sin(2.f * PI * F * h * T) + FMath::Sin(2.f * PI * F * 1.006f * h * T)) / (h + 0.4f);
			}
			return FMath::Clamp(S * 0.17f, -1.f, 1.f) * Env;
		});
		return true;
	}
	if (Name == TEXT("wasser"))
	{
		// Sanftes Wasser-Plätschern in der Therme Bad Radau
		WriteSamples(0.85f, [](float T)
		{
			const float Env = FMath::Sin(PI * FMath::Clamp(T / 0.85f, 0.f, 1.f));
			const float Noise = FMath::Sin(T * 1931.f) * FMath::Cos(T * 4127.f);
			const float Bub = FMath::Sin(2.f * PI * (340.f + 160.f * FMath::Sin(T * 18.f)) * T);
			return (0.55f * Noise + 0.45f * Bub) * Env * 0.32f;
		});
		return true;
	}
	if (Name == TEXT("klo"))
	{
		// WC-Spülung
		WriteSamples(1.05f, [](float T)
		{
			const float Env = FMath::Min(1.f, T * 12.f) * FMath::Clamp((1.05f - T) * 2.5f, 0.f, 1.f);
			const float Rush = FMath::Sin(T * 2890.f) * FMath::Sin(T * 6131.f);
			const float Swirl = FMath::Sin(2.f * PI * FMath::Lerp(240.f, 95.f, T / 1.05f) * T);
			return (0.65f * Rush + 0.35f * Swirl) * Env * 0.38f;
		});
		return true;
	}
	if (Name.StartsWith(TEXT("lied_")) && Name.Len() >= 8)
	{
		// Franzis 24 Lieder: Ziehharmonika (Wirtshaus) oder Blasmusik (Dorffest), 16 Takte zu je 1 Sekunde
		const bool bFest = Name[5] == TEXT('d');
		const int32 No = FMath::Clamp(FCString::Atoi(*Name.Mid(6)) - 1, 0, 11);
		const bool bWaltz = No % 3 == 1;
		const bool bYodel = No % 4 == 3;
		const int32 PerBar = bWaltz ? 3 : 4;
		FRandomStream Rnd(4711 + No * 97 + (bFest ? 5003 : 0));
		const float Keys[6] = { 261.63f, 293.66f, 246.94f, 329.63f, 220.f, 277.18f };
		const float Root = Keys[(No + (bFest ? 2 : 0)) % 6];
		auto Hz = [Root](int32 Semi) { return Root * FMath::Pow(2.f, Semi / 12.f); };
		const int32 Scale[15] = { -5, -3, -1, 0, 2, 4, 5, 7, 9, 11, 12, 14, 16, 17, 19 };
		const int32 Chords[16] = { 0, 0, 2, 2, 2, 2, 0, 0, 0, 0, 1, 1, 2, 2, 0, 0 }; // Tonika, Subdominante, Dominante
		const int32 Base[3] = { 0, 5, 7 };
		TArray<int32> Melody;
		int32 Step = 7;
		for (int32 Bar = 0; Bar < 16; ++Bar)
		{
			for (int32 n = 0; n < PerBar; ++n)
			{
				if (Bar >= 8 && Bar < 11) // dritte Zeile wiederholt die erste: das bleibt im Ohr
				{
					const int32 Again = Melody[(Bar - 8) * PerBar + n];
					Melody.Add(Again);
					continue;
				}
				const int32 Jump = bYodel && n % 2 == 1 ? 4 : 2;
				Step = FMath::Clamp(Step + Rnd.RandRange(-Jump, Jump), 2, 13);
				if (n == 0) // auf der Eins ein Ton aus dem Akkord
				{
					for (int32 Try = 0; Try < 7; ++Try)
					{
						const int32 s = FMath::Clamp(Step + (Try % 2 ? (Try + 1) / 2 : -Try / 2), 0, 14);
						const int32 Rel = (Scale[s] - Base[Chords[Bar]] + 24) % 12;
						if (Rel == 0 || Rel == 4 || Rel == 7)
						{
							Step = s;
							break;
						}
					}
				}
				Melody.Add(Bar == 15 ? 3 : Step); // Schluss auf dem Grundton
			}
		}
		WriteSamples(16.f, [&](float T)
		{
			const int32 Bar = FMath::Min(15, static_cast<int32>(T));
			const float InBar = T - Bar;
			const float NoteLen = 1.f / PerBar;
			const int32 n = FMath::Min(PerBar - 1, static_cast<int32>(InBar / NoteLen));
			const float NT = InBar - n * NoteLen;
			const float Env = FMath::Min(1.f, NT * 60.f) * FMath::Clamp((NoteLen - NT) * 25.f, 0.f, 1.f);
			const float F = Hz(Scale[Melody[Bar * PerBar + n]] + (bYodel && n % 2 == 1 ? 12 : 0));
			const float W = 2.f * PI * T;
			float Lead = FMath::Sin(W * F) + 0.5f * FMath::Sin(W * F * 2.f) + 0.25f * FMath::Sin(W * F * 3.f);
			Lead += bFest ? 0.18f * FMath::Sin(W * F * 4.f) + 0.1f * FMath::Sin(W * F * 5.f) : 0.5f * FMath::Sin(W * F * 1.008f);
			const int32 Chord = Base[Chords[Bar]];
			const float BeatLen = bWaltz ? 1.f / 3.f : 0.25f;
			const int32 Beat = FMath::Min(PerBar - 1, static_cast<int32>(InBar / BeatLen));
			const float BT = InBar - Beat * BeatLen;
			const bool bBass = bWaltz ? Beat == 0 : Beat % 2 == 0;
			float Back = 0.f;
			if (bBass)
			{
				const float B = Hz(Chord + (Beat == 2 ? 7 : 0) - 24);
				Back = (FMath::Sin(W * B) + 0.4f * FMath::Sin(W * B * 2.f)) * FMath::Exp(-BT * 9.f) * 0.5f;
			}
			else
			{
				Back = (FMath::Sin(W * Hz(Chord - 12)) + FMath::Sin(W * Hz(Chord - 8)) + FMath::Sin(W * Hz(Chord - 5))) * FMath::Exp(-BT * 14.f) * 0.16f;
			}
			if (bFest) // große Trommel und Schellen
			{
				Back += bBass ? 0.55f * FMath::Sin(2.f * PI * 65.f * BT) * FMath::Exp(-BT * 25.f)
					: 0.18f * FMath::Sin(BT * 39000.f) * FMath::Sin(BT * 23000.f) * FMath::Exp(-BT * 35.f);
			}
			return (Lead * Env * 0.27f + Back) * (bFest ? 0.82f : 0.95f) * FMath::Clamp((16.f - T) * 3.f, 0.f, 1.f);
		});
		return true;
	}
	if (Name.StartsWith(TEXT("franzi_lied")) && Name.Len() > 11)
	{
		// drei weitere Weisen: Polka, Walzer, Jodler (je 12 Noten, 3.6 Sekunden)
		static const float Tunes[3][12] = {
			{ 392.0f, 392.0f, 440.0f, 493.9f, 523.3f, 493.9f, 440.0f, 392.0f, 329.6f, 392.0f, 293.7f, 261.6f },
			{ 261.6f, 392.0f, 392.0f, 293.7f, 440.0f, 440.0f, 329.6f, 493.9f, 440.0f, 392.0f, 329.6f, 261.6f },
			{ 329.6f, 523.3f, 392.0f, 659.3f, 523.3f, 392.0f, 349.2f, 587.3f, 440.0f, 659.3f, 587.3f, 523.3f },
		};
		const int32 Which = FMath::Clamp(FCString::Atoi(*Name.Mid(11)) - 2, 0, 2);
		WriteSamples(3.6f, [Which](float T)
		{
			const int32 Step = FMath::Clamp(static_cast<int32>(T / 0.30f), 0, 11);
			const float LocalT = FMath::Fmod(T, 0.30f);
			const float Env = FMath::Min(1.f, LocalT * 30.f) * FMath::Clamp((0.30f - LocalT) * 18.f, 0.f, 1.f);
			const float Freq = Tunes[Which][Step] * (1.f + 0.015f * FMath::Sin(2.f * PI * 6.5f * T));
			return (0.6f * FMath::Sin(2.f * PI * Freq * T) + 0.25f * FMath::Sin(4.f * PI * Freq * T) + 0.15f * FMath::Sin(6.f * PI * Freq * T)) * Env * 0.65f;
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
