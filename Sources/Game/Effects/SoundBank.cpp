#include "o2/stdafx.h"
#include "SoundBank.h"

#include <cstdlib>

#include "Camera/SlowMotion.h"
#include "o2/Application/Haptics.h"

SoundBank* SoundBank::mInstance = nullptr;
Vec3F SoundBank::mListener;

void SoundBank::OnEnabled()
{
    mInstance = this;

    // Runs with no window to see (the checks) are silent, whatever the settings say
    if (getenv("O2_INVISIBLE_WINDOW"))
        mSilent = true;
}

void SoundBank::OnDisabled()
{
    if (mInstance == this)
        mInstance = nullptr;
}

void SoundBank::OnUpdate(float dt)
{
    // Real time: a clock slowed by pause or slow motion pulled the player's sound back again and again (stutter)
    float real = SlowMotion::GetRealDelta();
    dt = real > 0.0f ? real : dt;
    mTime += dt;
    UpdateMusic(dt);
    for (auto& voice : mVoices)
    {
        if (voice.left <= 0.0f)
            continue;

        voice.left -= dt;
        voice.player->Update(voice.fresh ? 0.0f : Math::Min(dt, 0.05f));
        voice.fresh = false;
        if (voice.left <= 0.0f)
        {
            voice.player->Stop();
            voice.cue = "";
        }
    }
}

void SoundBank::PlayCue(const String& name, float volume, float pitch)
{
    Start(name, volume, pitch);
}

void SoundBank::Start(const String& name, float volume, float pitch)
{
    if (mMuted || mSilent || volume <= 0.01f)
        return;

    const SoundCue* cue = nullptr;
    for (auto& candidate : cues)
    {
        if (candidate.name == name)
            cue = &candidate;
    }

    if (!cue || cue->sounds.IsEmpty())
        return;

    // Not more often than its cooldown, not more of it at once than its voices
    auto last = mLast.find(name.Data());
    if (last != mLast.end() && mTime - last->second < cue->cooldown)
        return;

    // Another variant than the last one: the same sound twice in a row is what the ear catches first
    auto lastVariant = mLastVariant.find(name.Data());
    int variant = PickCueVariant(*cue, lastVariant != mLastVariant.end() ? lastVariant->second : -1);
    if (variant < 0)
        return;

    int playing = 0;
    for (auto& voice : mVoices)
        playing += voice.left > 0.0f && voice.cue == name ? 1 : 0;

    if (playing >= Math::Max(cue->voices, 1))
        return;

    // A free player, a new one while the pool is not full, the one ending soonest otherwise
    Voice* chosen = nullptr;
    for (auto& voice : mVoices)
    {
        if (voice.left <= 0.0f)
        {
            chosen = &voice;
            break;
        }
    }

    if (!chosen && (int)mVoices.size() < Math::Max(players, 1))
    {
        mVoices.push_back(Voice{ mmake<SoundPlayer>(), String(), 0.0f });
        chosen = &mVoices.back();
    }

    if (!chosen)
    {
        chosen = &mVoices[0];
        for (auto& voice : mVoices)
        {
            if (voice.left < chosen->left)
                chosen = &voice;
        }
    }

    mLastVariant[name.Data()] = variant;
    const AssetRef<SoundAsset>& sound = cue->sounds[variant];
    float wander = 1.0f + Math::Random(-cue->pitchJitter, cue->pitchJitter);
    float finalPitch = Math::Clamp(pitch*wander, 0.25f, 4.0f);
    float loudness = 1.0f - Math::Random(0.0f, cue->volumeJitter);

    chosen->player->Stop();
    chosen->player->SetSound(sound);
    chosen->player->SetVolume(Math::Clamp(volume*loudness*cue->volume*this->volume, 0.0f, 2.0f));
    chosen->player->SetPitch(finalPitch);
    chosen->player->RewindAndPlay();
    chosen->cue = name;
    chosen->fresh = true;
    chosen->left = chosen->player->GetDuration()/finalPitch + 0.05f;
    mLast[name.Data()] = mTime;
    mPlayed[name.Data()]++;
}

void SoundBank::PlayMusic(const String& name)
{
    if (mMusic == name)
        return;

    mMusic = name;
    for (auto& track : mTracks)
        track.target = 0.0f;

    if (mMusicOn)
        StartMusic(name);
}

void SoundBank::StopMusic()
{
    mMusic = "";
    for (auto& track : mTracks)
        track.target = 0.0f;
}

void SoundBank::DuckMusic(float seconds)
{
    mDuckLeft = Math::Max(mDuckLeft, seconds);
}

void SoundBank::SetMusicOn(bool on)
{
    if (mMusicOn == on)
        return;

    mMusicOn = on;
    if (!on)
    {
        for (auto& track : mTracks)
            track.target = 0.0f;
    }
    else if (!mMusic.IsEmpty())
        StartMusic(mMusic);
}

bool SoundBank::IsMusicOn() const
{
    return mMusicOn;
}

String SoundBank::GetMusic() const
{
    return mMusicOn ? mMusic : String();
}

void SoundBank::StartMusic(const String& name)
{
    if (mSilent)
        return;

    const SoundCue* cue = nullptr;
    for (auto& candidate : cues)
    {
        if (candidate.name == name)
            cue = &candidate;
    }

    if (!cue || cue->sounds.IsEmpty())
        return;

    auto lastVariant = mLastVariant.find(name.Data());
    int variant = PickCueVariant(*cue, lastVariant != mLastVariant.end() ? lastVariant->second : -1);
    if (variant < 0)
        return;

    // The quieter track gives way to the new music; the other one fades out
    Track& track = mTracks[0].volume <= mTracks[1].volume ? mTracks[0] : mTracks[1];
    for (auto& other : mTracks)
        other.target = 0.0f;

    if (!track.player)
        track.player = mmake<SoundPlayer>();

    mLastVariant[name.Data()] = variant;

    track.player->Stop();
    track.player->SetSound(cue->sounds[variant]);
    track.player->SetVolume(0.0f);
    track.looped = track.player->GetDuration() < 60.0f;
    track.player->SetLoop(track.looped ? Loop::Repeat : Loop::None);
    track.player->RewindAndPlay();
    track.cue = name;
    track.volume = 0.0f;
    track.target = 1.0f;
    mPlayed[name.Data()]++;
}

void SoundBank::UpdateMusic(float dt)
{
    mDuckLeft = Math::Max(0.0f, mDuckLeft - dt);
    float duckTarget = mDuckLeft > 0.0f ? musicDuck : 1.0f;
    mDuck += Math::Clamp(duckTarget - mDuck, -dt*3.0f, dt*1.0f);

    float step = dt/Math::Max(musicFade, 0.01f);
    for (auto& track : mTracks)
    {
        if (!track.player || track.cue.IsEmpty())
            continue;

        track.volume += Math::Clamp(track.target - track.volume, -step, step);
        if (track.volume <= 0.0f && track.target <= 0.0f)
        {
            track.player->Stop();
            track.cue = "";
            continue;
        }

        track.player->SetVolume(track.volume*mDuck*musicVolume*volume);
        track.player->Update(Math::Min(dt, 0.05f));
    }

    // A long piece nearing its end hands over to the next variant of its music, the two cross-fading
    for (auto& track : mTracks)
    {
        if (track.player && !track.looped && track.target > 0.0f && track.cue == mMusic && mMusicOn &&
            track.player->GetDuration() - track.player->GetTime() < musicFade + 0.2f)
        {
            StartMusic(mMusic);
            break;
        }
    }
}

void SoundBank::PlayHaptic(const String& kind)
{
    PlayHapticAt(kind, 1.0f);
}

void SoundBank::PlayHapticAt(const String& kind, float strength)
{
    if (!mHaptics || strength <= 0.01f)
        return;

    // The battle: a knock of the engine and, for the big ones, a rumble dying away (intensity, sharpness, seconds)
    struct Pulse { const char* kind; float intensity; float sharpness; float duration; };
    static const Pulse pulses[] = {
        { "light", 0.6f, 0.5f, 0.0f }, { "medium", 0.85f, 0.45f, 0.0f }, { "heavy", 1.0f, 0.35f, 0.2f },
        { "shot", 0.9f, 0.55f, 0.08f }, { "shot_heavy", 1.0f, 0.3f, 0.3f }, { "tick", 0.55f, 0.8f, 0.0f },
        { "hit", 0.6f, 0.6f, 0.0f }, { "break", 0.75f, 0.7f, 0.0f }, { "crumble", 0.85f, 0.4f, 0.35f },
        { "explosion", 1.0f, 0.3f, 0.45f }, { "collapse", 1.0f, 0.2f, 0.9f } };

    const Pulse* pulse = nullptr;
    for (auto& candidate : pulses)
    {
        if (kind == candidate.kind)
            pulse = &candidate;
    }

    float power = pulse ? Math::Clamp01(pulse->intensity*strength*hapticPower) : 1.0f;

    // The knocks of many blasts at once are one: the hand feels a rhythm, not a buzz - unless a stronger one comes
    float since = mTime - mLastHaptic;
    if (since < hapticGap && power <= mLastHapticStrength)
        return;

    mLastHaptic = mTime;
    mLastHapticStrength = power;
    mPlayed[std::string("haptic_") + kind.Data()]++;
    if (pulse)
        Haptics::Pulse(power, pulse->sharpness, pulse->duration*Math::Lerp(0.5f, 1.0f, strength));
    else
        Haptics::PlayNamed(kind);
}

void SoundBank::SetMuted(bool muted)
{
    mMuted = muted;
    if (muted)
    {
        for (auto& voice : mVoices)
        {
            voice.player->Stop();
            voice.left = 0.0f;
        }
    }
}

bool SoundBank::IsMuted() const
{
    return mMuted;
}

void SoundBank::SetHapticsOn(bool on)
{
    mHaptics = on;
}

bool SoundBank::IsHapticsOn() const
{
    return mHaptics;
}

String SoundBank::GetStats() const
{
    String stats;
    for (auto& played : mPlayed)
        stats += String(played.first.c_str()) + ":" + String(played.second) + " ";

    return stats;
}

void SoundBank::Play(const String& name, float volume, float pitch)
{
    if (mInstance)
        mInstance->Start(name, volume, pitch);
}

void SoundBank::PlayAt(const String& name, const Vec3F& position, float volume, float pitch)
{
    if (!mInstance)
        return;

    float distance = (position - mListener).Length();
    float share = Math::Clamp01((distance - mInstance->hearing)/
                                Math::Max(mInstance->fading - mInstance->hearing, 1.0f));
    mInstance->Start(name, volume*Math::Lerp(1.0f, mInstance->farthest, share), pitch);
}

void SoundBank::Haptic(const String& kind, float strength)
{
    if (mInstance)
        mInstance->PlayHapticAt(kind, strength);
}

void SoundBank::SetListener(const Vec3F& position)
{
    mListener = position;
}

int SoundBank::PickVariant(int count, int last)
{
    if (count <= 1)
        return 0;

    // Math::Random of integers truncates: its max never comes, so the ranges are one wider
    int variant = Math::Min(Math::Random(0, count), count - 1);
    if (variant == last)
        variant = (variant + Math::Min(Math::Random(1, count), count - 1))%count;

    return variant;
}

int SoundBank::PickReadyVariant(const std::vector<bool>& ready, int last)
{
    Vector<int> here;
    for (int i = 0; i < (int)ready.size(); i++)
    {
        if (ready[i])
            here.Add(i);
    }

    if (here.IsEmpty())
        return -1;

    return here[PickVariant(here.Count(), here.IndexOf(last))];
}

int SoundBank::PickCueVariant(const SoundCue& cue, int last)
{
    std::vector<bool> ready;
    for (auto& sound : cue.sounds)
        ready.push_back(sound.IsValid());

    return PickReadyVariant(ready, last);
}
// --- META ---

DECLARE_CLASS(SoundCue, SoundCue);

DECLARE_CLASS(SoundBank, SoundBank);
// --- END META ---
