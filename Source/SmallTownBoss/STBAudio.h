#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "STBAudio.generated.h"

class UAudioComponent;
class USoundWaveProcedural;

// Spielt die WAV-Dateien aus dem Ordner "Audio" neben der .uproject (22050 Hz, mono, 16 Bit).
// Fehlt eine Effekt-Datei (Hupe, Klingel, Münze, Tür, Goaß, Motor, Franzis Gesang), wird sie prozedural erzeugt.
UCLASS()
class ASTBAudio : public AActor
{
	GENERATED_BODY()

public:
	enum EChannel { Voice, Radio, Engine, Horn, Door, Goat, Chat1, Chat2, Murmur, Song, ChannelCount };

	ASTBAudio();
	virtual void Tick(float DeltaSeconds) override;

	void Play(EChannel Channel, const FString& Name, float Volume, bool bLoop = false);
	void Stop(EChannel Channel);
	void StopVoice() { Queue.Reset(); Stop(Voice); }
	void SetVolume(EChannel Channel, float Volume);
	void SetPitch(EChannel Channel, float Pitch);
	void SetMaster(float Volume); // Regler in den Einstellungen
	bool IsPlaying(EChannel Channel) const;
	float Remaining(EChannel Channel) const { return Left[Channel]; } // Sekunden bis zum Ende

	// Sätze nacheinander sprechen (Figur 0.., 90 = du, 91 = Radio). Gibt die Länge in Sekunden zurück.
	float Say(int32 VoiceId, const FString& Text);
	// Sofort auf einem eigenen Kanal, damit mehrere durcheinander reden können.
	float SayOn(EChannel Channel, int32 VoiceId, const FString& Text, float Volume);
	static FString FileName(int32 VoiceId, const FString& Text);
	bool IsSpeaking() const { return IsPlaying(Voice) || Queue.Num() > 0; }
	int32 Speaker() const { return IsPlaying(Voice) ? VoiceNow : -1; } // Stimme, die gerade zu hören ist

private:
	UPROPERTY()
	TArray<UAudioComponent*> Comps;

	UPROPERTY()
	TArray<USoundWaveProcedural*> Waves;

	TArray<TArray<uint8>> Data;
	TArray<float> Left;
	TArray<bool> Loops;
	TArray<FString> Queue;
	int32 VoiceNow = -1;
	float Master = 1.f;
	TArray<float> Loud; // Lautstärke je Kanal ohne Regler

	static bool Load(const FString& Name, TArray<uint8>& Out);
	static bool GenerateSynth(const FString& Name, TArray<uint8>& Out);
};
