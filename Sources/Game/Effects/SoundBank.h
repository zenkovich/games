#pragma once

#include "o2/Assets/Types/SoundAsset.h"
#include "o2/Scene/Component.h"
#include "o2/Sound/SoundPlayer.h"

#include <map>

using namespace o2;

// A sound the game plays by its name: one of its variants picked at random, at its own volume, a little higher or
// lower each time, not more often than its cooldown and not more of it at once than its voices
class SoundCue: public ISerializable
{
public:
    String                       name;               // @SERIALIZABLE
    Vector<AssetRef<SoundAsset>> sounds;             // Variants, one picked at random @SERIALIZABLE
    float                        volume = 1.0f;      // @SERIALIZABLE
    float                        pitchJitter = 0.08f; // The pitch wanders by this share either way @SERIALIZABLE
    float                        volumeJitter = 0.12f; // The volume wanders by this share down @SERIALIZABLE
    float                        cooldown = 0.05f;   // Seconds before it sounds again @SERIALIZABLE
    int                          voices = 3;         // Of it at once at most @SERIALIZABLE

    bool operator==(const SoundCue& other) const { return name == other.name; }

    SERIALIZABLE(SoundCue);
};

// The sounds and the haptics of the game, played by name from the scripts and from anywhere in the code through the
// bank in the scene: a pool of players shared by all the cues, the sounds of the world quieter far from the battery
class SoundBank: public Component
{
public:
    Vector<SoundCue> cues;       // @SERIALIZABLE @EDITOR_PROPERTY
    int   players = 16;          // Sounds at once at most @SERIALIZABLE @EDITOR_PROPERTY
    float volume = 1.0f;         // @SERIALIZABLE @EDITOR_PROPERTY
    float hearing = 2600.0f;     // A sound of the world is heard at full volume this near the battery ... @SERIALIZABLE @EDITOR_PROPERTY
    float fading = 9000.0f;      // ... and at its quietest this far @SERIALIZABLE @EDITOR_PROPERTY
    float farthest = 0.2f;       // Its volume there @SERIALIZABLE @EDITOR_PROPERTY
    float hapticGap = 0.06f;     // Seconds between two haptics at least, unless the later one is stronger @SERIALIZABLE @EDITOR_PROPERTY
    float hapticPower = 1.0f;    // All the haptics stronger or weaker @SERIALIZABLE @EDITOR_PROPERTY
    float musicVolume = 0.5f;    // The music under the sounds @SERIALIZABLE @EDITOR_PROPERTY
    float musicFade = 1.5f;      // Seconds a piece of music takes to come in or go out @SERIALIZABLE @EDITOR_PROPERTY
    float musicDuck = 0.35f;     // The share of the music's volume while a jingle plays over it @SERIALIZABLE @EDITOR_PROPERTY

public:
    // Plays the cue at the volume and the pitch @SCRIPTABLE
    void PlayCue(const String& name, float volume, float pitch);

    // Plays a haptic: tap, light, medium, heavy, success, warning, error (the interface); shot, shot_heavy, tick,
    // hit, break, crumble, explosion, collapse (the battle) @SCRIPTABLE
    void PlayHaptic(const String& kind);

    // Plays a haptic of the battle at a share of its strength
    void PlayHapticAt(const String& kind, float strength);

    // Turns the sounds off and on @SCRIPTABLE
    void SetMuted(bool muted);

    // Returns true while the sounds are off @SCRIPTABLE
    bool IsMuted() const;

    // Turns the haptics off and on @SCRIPTABLE
    void SetHapticsOn(bool on);

    // Returns true while the haptics are on @SCRIPTABLE
    bool IsHapticsOn() const;

    // Plays the music of the cue in a loop, one of its variants, fading over from the music before; the same cue
    // playing already goes on @SCRIPTABLE
    void PlayMusic(const String& name);

    // Fades the music out @SCRIPTABLE
    void StopMusic();

    // Lowers the music for the seconds, a jingle playing over it @SCRIPTABLE
    void DuckMusic(float seconds);

    // Turns the music off and on @SCRIPTABLE
    void SetMusicOn(bool on);

    // Returns true while the music is on @SCRIPTABLE
    bool IsMusicOn() const;

    // Returns the name of the music cue playing, empty when none @SCRIPTABLE
    String GetMusic() const;

    // Returns how many times each cue and haptic sounded, "name:count" by spaces: for the checks @SCRIPTABLE
    String GetStats() const;

    // Plays the cue of the bank in the scene
    static void Play(const String& name, float volume = 1.0f, float pitch = 1.0f);

    // Plays the cue of a sound in the world: quieter the farther it is from the battery
    static void PlayAt(const String& name, const Vec3F& position, float volume = 1.0f, float pitch = 1.0f);

    // Plays a haptic through the bank in the scene, when they are on, at a share of its strength
    static void Haptic(const String& kind, float strength = 1.0f);

    // Sets where the battery hears the world from
    static void SetListener(const Vec3F& position);

    // A variant of count other than the last one played (-1 for none), at random
    static int PickVariant(int count, int last);

    SERIALIZABLE(SoundBank);
    CLONEABLE_REF(SoundBank);

    REF_COUNTERABLE_IMPL(Component);

protected:
    void OnEnabled() override;
    void OnDisabled() override;
    void OnUpdate(float dt) override;

private:
    struct Voice
    {
        Ref<SoundPlayer> player;
        String           cue;
        float            left = 0.0f;   // Seconds it still plays
        bool             fresh = false; // Started this frame: its clock does not run the whole frame ahead of it
    };

    struct Track
    {
        Ref<SoundPlayer> player;
        String           cue;
        float            volume = 0.0f; // Of the music volume, fading toward the target
        float            target = 0.0f;
        bool             looped = false; // A short loop repeats itself; a long piece hands over to the next one
    };

    std::vector<Voice>           mVoices;
    Track                        mTracks[2];      // The music playing and the one fading out
    String                       mMusic;          // The music cue asked for
    float                        mDuckLeft = 0.0f;
    float                        mDuck = 1.0f;
    std::map<std::string, float> mLast;           // The time each cue last sounded
    std::map<std::string, int>   mLastVariant;    // The variant each cue last played: the next one is another
    std::map<std::string, int>   mPlayed;         // Times each cue and haptic sounded
    float                        mTime = 0.0f;
    float                        mLastHaptic = -1.0f;
    float                        mLastHapticStrength = 0.0f;
    bool                         mMuted = false;  // @SERIALIZABLE
    bool                         mHaptics = true; // @SERIALIZABLE
    bool                         mMusicOn = true; // @SERIALIZABLE
    bool                         mSilent = false; // A run with no window: no sound at all

    static SoundBank* mInstance;
    static Vec3F      mListener;

private:
    void Start(const String& name, float volume, float pitch);

    // Fades the tracks toward their targets, stops the silent ones
    void UpdateMusic(float dt);

    // Starts the music cue on a free track
    void StartMusic(const String& name);
};
// --- META ---

CLASS_BASES_META(SoundCue)
{
    BASE_CLASS(ISerializable);
}
END_META;
CLASS_FIELDS_META(SoundCue)
{
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().NAME(name);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().NAME(sounds);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(volume);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.08f).NAME(pitchJitter);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.12f).NAME(volumeJitter);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.05f).NAME(cooldown);
    FIELD().PUBLIC().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(3).NAME(voices);
}
END_META;
CLASS_METHODS_META(SoundCue)
{
}
END_META;

CLASS_BASES_META(SoundBank)
{
    BASE_CLASS(Component);
}
END_META;
CLASS_FIELDS_META(SoundBank)
{
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().NAME(cues);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(16).NAME(players);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(volume);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(2600.0f).NAME(hearing);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(9000.0f).NAME(fading);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.2f).NAME(farthest);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.06f).NAME(hapticGap);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.0f).NAME(hapticPower);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.5f).NAME(musicVolume);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(1.5f).NAME(musicFade);
    FIELD().PUBLIC().EDITOR_PROPERTY_ATTRIBUTE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(0.35f).NAME(musicDuck);
    FIELD().PRIVATE().NAME(mVoices);
    FIELD().PRIVATE().NAME(mTracks);
    FIELD().PRIVATE().NAME(mMusic);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mDuckLeft);
    FIELD().PRIVATE().DEFAULT_VALUE(1.0f).NAME(mDuck);
    FIELD().PRIVATE().NAME(mLast);
    FIELD().PRIVATE().NAME(mLastVariant);
    FIELD().PRIVATE().NAME(mPlayed);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mTime);
    FIELD().PRIVATE().DEFAULT_VALUE(-1.0f).NAME(mLastHaptic);
    FIELD().PRIVATE().DEFAULT_VALUE(0.0f).NAME(mLastHapticStrength);
    FIELD().PRIVATE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(false).NAME(mMuted);
    FIELD().PRIVATE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(true).NAME(mHaptics);
    FIELD().PRIVATE().SERIALIZABLE_ATTRIBUTE().DEFAULT_VALUE(true).NAME(mMusicOn);
    FIELD().PRIVATE().DEFAULT_VALUE(false).NAME(mSilent);
}
END_META;
CLASS_METHODS_META(SoundBank)
{

    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, PlayCue, const String&, float, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, PlayHaptic, const String&);
    FUNCTION().PUBLIC().SIGNATURE(void, PlayHapticAt, const String&, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetMuted, bool);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsMuted);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetHapticsOn, bool);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsHapticsOn);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, PlayMusic, const String&);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, StopMusic);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, DuckMusic, float);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(void, SetMusicOn, bool);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(bool, IsMusicOn);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, GetMusic);
    FUNCTION().PUBLIC().SCRIPTABLE_ATTRIBUTE().SIGNATURE(String, GetStats);
    FUNCTION().PUBLIC().SIGNATURE_STATIC(void, Play, const String&, float, float);
    FUNCTION().PUBLIC().SIGNATURE_STATIC(void, PlayAt, const String&, const Vec3F&, float, float);
    FUNCTION().PUBLIC().SIGNATURE_STATIC(void, Haptic, const String&, float);
    FUNCTION().PUBLIC().SIGNATURE_STATIC(void, SetListener, const Vec3F&);
    FUNCTION().PUBLIC().SIGNATURE_STATIC(int, PickVariant, int, int);
    FUNCTION().PROTECTED().SIGNATURE(void, OnEnabled);
    FUNCTION().PROTECTED().SIGNATURE(void, OnDisabled);
    FUNCTION().PROTECTED().SIGNATURE(void, OnUpdate, float);
    FUNCTION().PRIVATE().SIGNATURE(void, Start, const String&, float, float);
    FUNCTION().PRIVATE().SIGNATURE(void, UpdateMusic, float);
    FUNCTION().PRIVATE().SIGNATURE(void, StartMusic, const String&);
}
END_META;
// --- END META ---
