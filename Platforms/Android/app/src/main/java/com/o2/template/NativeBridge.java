package com.o2.template;

import android.content.Context;
import android.content.res.AssetManager;

/**
 * Thin Java side of the JNI bridge into the native Game shared library.
 * Corresponding C++ exports live in Platforms/Android/app/src/main/cpp/JavaBridge.cpp
 * and are linked into the Game.so produced by the project-level CMake build.
 */
public final class NativeBridge {
    static {
        System.loadLibrary("Game");
    }

    private NativeBridge() {}

    /**
     * Called once from {@link GLView.Renderer#onSurfaceChanged} after the EGL/GLES2
     * context is live. Passes all state the native side needs to bootstrap.
     */
    public static native void init(Context activity,
                                   AssetManager assetManager,
                                   String dataPath,
                                   int width,
                                   int height);

    /**
     * The activity went to the background ({@link MainActivity#onPause}) or came back ({@link MainActivity#onResume}),
     * on the UI thread: the GL thread stops by itself, the sound is stopped here.
     */
    public static native void pause();
    public static native void resume();

    /** The same on the GL thread, for the game: Application::SetActive (the update checks and restarts it makes). */
    public static native void active(boolean active);

    /** Called every frame from {@link GLView.Renderer#onDrawFrame}. */
    public static native void step();

    /** Touch/pointer delivery from {@link MainActivity#onTouchEvent}. */
    public static native void touchDown(int pointerId, float x, float y);
    public static native void touchMove(int pointerId, float x, float y);
    public static native void touchUp(int pointerId, float x, float y);

    /** The safe area from {@link MainActivity}: the cutout, the bars on screen, the rounded corners, in pixels. */
    public static native void safeArea(float left, float top, float right, float bottom);

    /** The thermal status of the device (PowerManager.THERMAL_STATUS_*), from {@link MainActivity}. */
    public static native void thermalStatus(int status);

    /** The thermal headroom forecast for 10 s (PowerManager.getThermalHeadroom), NaN when unknown. */
    public static native void thermalHeadroom(float headroom);

    /** The refresh rate the display runs at now, from {@link MainActivity}. */
    public static native void displayRate(float rate);
}
