#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TTEffects.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;
class USoundAttenuation;
class USoundBase;

/**
 * All short-lived effects of the game: sparks, dust, tracers, muzzle flashes and one-shot sounds.
 * Particles are instances of two meshes that are updated once per frame, so a shot never spawns an actor.
 * Nothing here draws blood: hits on people are amber sparks, like everything the Time Torch touches.
 */
UCLASS()
class TIMETORCH_API ATTEffects : public AActor
{
	GENERATED_BODY()

public:
	ATTEffects();

	static ATTEffects* Get(const UObject* WorldContext);

	virtual void Tick(float DeltaSeconds) override;

	void Tracer(const FVector& From, const FVector& To, const FLinearColor& Color);
	void MuzzleFlash(const FVector& Where, const FVector& Direction);
	/** The player asked for calm effects: no muzzle flashes, no blinking police lights. */
	bool IsCalm() const;
	/** Bullet on a surface: sparks and a puff of dust. */
	/** bPerson: amber sparks, no dust. What was hit gives the sound; without it there is none. */
	void Impact(const FVector& Where, const FVector& Normal, bool bPerson, const TCHAR* Sound = nullptr);
	/** What a bullet sounds like on this: iron, a coat or a wall. */
	static const TCHAR* HitSound(const AActor* What);
	/** Sparks in the colour of the torch rising from a person who is sent home. */
	void TimeBurst(const FVector& Where, int32 Count = 46);
	void Smoke(const FVector& Where, const FVector& Velocity, float Size, float Life, float Alpha = 0.35f);
	/** A grenade or a rocket bursts: fire, smoke, light, noise, and the picture trembles. Calm effects: no flash and no trembling. */
	void Blast(const FVector& Where, float Radius);
	/** What a rocket leaves behind it. */
	void Trail(const FVector& Where, const FVector& Direction);
	/** A pane breaks: pieces fall from an opening around a place. */
	void Glass(const FVector& Where, const FVector& Out, float HalfWidth, float HalfHeight);
	/** A grenade meets a wall or the ground. Loud: 0 to 1. */
	void Knock(const FVector& Where, float Loud);
	/** The way a grenade would take; an empty list hides it. */
	void ShowWay(const TArray<FVector>& Points);

	/** Plays /Game/TT/Audio/<Name>; silent when the sound has not been generated. */
	/** bFar: heard over many streets. */
	void Play(const TCHAR* Name, const FVector& Where, float Volume = 1.f, float Pitch = 1.f, bool bFar = false);
	void Play2D(const TCHAR* Name, float Volume = 1.f, float Pitch = 1.f);
	/** Somebody near the player calls out one of the recordings of a group of TTCallLogic.h; unknown groups are silent.
	 * Machines, people and police one at a time; zombies and the player beside them. Never over the radio, slower in torch light. */
	void Call(const FString& Group, const FVector& Where, float Pitch = 1.f);
	/** The player: Hurt, Down or Breath, with the voice of Ember or of the man. */
	void CallOwn(const TCHAR* Moment);
	/** Somebody speaks to the player: nobody calls out for so long. */
	void Hush(float Seconds);
	/** A driver is annoyed with the player; not all of them at once. */
	void Honk(const FVector& Where);
	static USoundBase* Sound(const TCHAR* Name);
	/** One of the takes <Name>, <Name>2, <Name>3..., never the same twice in a row. */
	USoundBase* Take(const TCHAR* Name);
	/** The same as Sound, but the sound stays in memory. */
	USoundBase* Kept(const TCHAR* Name);
	USoundAttenuation* GetAttenuation() const { return Attenuation; }

	int32 GetParticleCount() const { return Sparks.Num() + Puffs.Num(); }

protected:
	virtual void BeginPlay() override;

private:
	struct FParticle
	{
		FVector Location = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		float Age = 0.f;
		float Life = 1.f;
		float Size = 1.f;
		/** Length of a streak along its velocity; 0 = round. */
		float Length = 0.f;
		float Gravity = 0.f;
		float Alpha = 1.f;
		float Growth = 0.f;
		/** Smoke: 0 is grey, 1 black, 2 fire. */
		float Tone = 0.f;
		/** Seconds until it is seen. */
		float Wait = 0.f;
	};

	/** Where: null for the player. */
	void SayOne(const FString& Group, const FVector* Where, float Pitch);
	void AddSpark(const FVector& Where, const FVector& Velocity, float Life, float Size, float Length, float Gravity);
	void Update(TArray<FParticle>& Particles, UInstancedStaticMeshComponent* Layer, int32 Capacity, float DeltaSeconds);

	static constexpr int32 MaxSparks = 320;
	static constexpr int32 MaxPuffs = 200;
	static constexpr int32 MaxPieces = 160;
	static constexpr int32 MaxDots = 48;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> SparkLayer;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> SmokeLayer;

	/** Pieces of glass, and the dots of the way of a grenade. */
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> PieceLayer;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> DotLayer;

	UPROPERTY(VisibleAnywhere, Category = "Effects")
	TObjectPtr<UPointLightComponent> Burst;

	UPROPERTY(VisibleAnywhere, Category = "Effects")
	TObjectPtr<UPointLightComponent> Flash;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> Attenuation;

	/** Shots of the battle royale carry over many streets. */
	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> FarAttenuation;

	/** Every sound that was asked for, also the ones that do not exist, so that none is looked for twice. */
	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<USoundBase>> KnownSounds;

	TArray<FParticle> Sparks;
	TArray<FParticle> Puffs;
	TArray<FParticle> Pieces;
	float FlashTime = 0.f;
	float BurstTime = 0.f;
	double NextGlass = 0.0, NextKnock = 0.0;
	/** Real time from which the next call may be heard: of anybody, and of each group. */
	double NextCall[3] = {};
	double NextHorn = 0.0;
	TMap<FString, double> NextOfGroup;
	TMap<FString, FIntPoint> Takes;
	TMap<FString, int32> LastOfGroup;
	double NextHit = 0.0;
};
