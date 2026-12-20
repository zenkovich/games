package com.o2.template;

import android.app.Activity;
import android.content.Context;
import android.hardware.display.DisplayManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.PowerManager;
import android.view.Display;
import android.view.RoundedCorner;
import android.view.WindowInsets;
import android.view.WindowManager;

import androidx.core.graphics.Insets;
import androidx.core.view.ViewCompat;
import androidx.core.view.WindowCompat;
import androidx.core.view.WindowInsetsCompat;
import androidx.core.view.WindowInsetsControllerCompat;

public final class MainActivity extends Activity {
    private GLView glView;
    private PowerManager.OnThermalStatusChangedListener thermalListener;
    private DisplayManager.DisplayListener displayListener;
    private final Handler headroomHandler = new Handler(Looper.getMainLooper());
    // Some phones keep the thermal status at none while they throttle: the headroom tells how close they are
    private final Runnable headroomPoll = new Runnable() {
        @Override public void run() {
            if (Build.VERSION.SDK_INT >= 30) {
                final float headroom = ((PowerManager)getSystemService(Context.POWER_SERVICE)).getThermalHeadroom(10);
                glView.queueEvent(() -> NativeBridge.thermalHeadroom(headroom));
            }
            headroomHandler.postDelayed(this, 2000);
        }
    };

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        // Made by the app, the external files folder is the app's own: a scenario pushed there by adb can be read
        getExternalFilesDir(null);

        // The game draws under the cutout and the hidden system bars; the safe area tells it where they are
        WindowCompat.setDecorFitsSystemWindows(getWindow(), false);
        if (Build.VERSION.SDK_INT >= 28) {
            WindowManager.LayoutParams attributes = getWindow().getAttributes();
            attributes.layoutInDisplayCutoutMode = Build.VERSION.SDK_INT >= 30
                ? WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
                : WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(attributes);
        }

        preferSixtyHertz();

        glView = new GLView(this, getAssets(), getFilesDir().getAbsolutePath());
        setContentView(glView);

        ViewCompat.setOnApplyWindowInsetsListener(glView, (view, insets) -> {
            reportSafeArea(insets);
            return insets;
        });

        hideSystemBars();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus)
            hideSystemBars();
    }

    // The game draws 60 frames a second: a 120 Hz screen shows them unevenly and heats the phone for nothing
    private void preferSixtyHertz() {
        Display display = getWindowManager().getDefaultDisplay();
        Display.Mode current = display.getMode();
        for (Display.Mode mode : display.getSupportedModes()) {
            if (mode.getPhysicalWidth() == current.getPhysicalWidth() && mode.getPhysicalHeight() == current.getPhysicalHeight()
                && Math.abs(mode.getRefreshRate() - 60.0f) < 1.0f) {
                WindowManager.LayoutParams attributes = getWindow().getAttributes();
                attributes.preferredDisplayModeId = mode.getModeId();
                getWindow().setAttributes(attributes);
                break;
            }
        }
    }

    private void reportDisplayRate() {
        final float rate = getWindowManager().getDefaultDisplay().getRefreshRate();
        glView.queueEvent(() -> NativeBridge.displayRate(rate));
    }

    private void reportThermalStatus(final int status) {
        glView.queueEvent(() -> NativeBridge.thermalStatus(status));
    }

    private void hideSystemBars() {
        WindowInsetsControllerCompat controller = WindowCompat.getInsetsController(getWindow(), getWindow().getDecorView());
        controller.setSystemBarsBehavior(WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
        controller.hide(WindowInsetsCompat.Type.systemBars());
    }

    // The cutout, the bars that stay on screen and the rounded corners, in pixels as the surface
    private void reportSafeArea(WindowInsetsCompat insets) {
        Insets safe = insets.getInsets(WindowInsetsCompat.Type.systemBars() | WindowInsetsCompat.Type.displayCutout());
        int left = safe.left, top = safe.top, right = safe.right, bottom = safe.bottom;

        if (Build.VERSION.SDK_INT >= 31) {
            WindowInsets platform = insets.toWindowInsets();
            if (platform != null) {
                top = Math.max(top, Math.max(cornerInset(platform, RoundedCorner.POSITION_TOP_LEFT),
                                             cornerInset(platform, RoundedCorner.POSITION_TOP_RIGHT)));
                bottom = Math.max(bottom, Math.max(cornerInset(platform, RoundedCorner.POSITION_BOTTOM_LEFT),
                                                   cornerInset(platform, RoundedCorner.POSITION_BOTTOM_RIGHT)));
            }
        }

        final float l = left, t = top, r = right, b = bottom;
        glView.queueEvent(() -> NativeBridge.safeArea(l, t, r, b));
    }

    // How far a rounded corner reaches along the edges where a control would lose its corner to it
    private static int cornerInset(WindowInsets insets, int position) {
        if (Build.VERSION.SDK_INT < 31)
            return 0;

        RoundedCorner corner = insets.getRoundedCorner(position);
        return corner != null ? Math.round(corner.getRadius()*0.3f) : 0;
    }

    @Override
    protected void onPause() {
        super.onPause();
        if (Build.VERSION.SDK_INT >= 29 && thermalListener != null)
            ((PowerManager)getSystemService(Context.POWER_SERVICE)).removeThermalStatusListener(thermalListener);
        if (displayListener != null)
            ((DisplayManager)getSystemService(Context.DISPLAY_SERVICE)).unregisterDisplayListener(displayListener);
        headroomHandler.removeCallbacks(headroomPoll);
        NativeBridge.pause();
        // Queued before onPause: the GL thread runs it before it stops
        glView.queueEvent(() -> NativeBridge.active(false));
        glView.onPause();
    }

    @Override
    protected void onResume() {
        super.onResume();
        glView.onResume();
        NativeBridge.resume();
        glView.queueEvent(() -> NativeBridge.active(true));

        if (Build.VERSION.SDK_INT >= 29) {
            PowerManager power = (PowerManager)getSystemService(Context.POWER_SERVICE);
            thermalListener = this::reportThermalStatus;
            power.addThermalStatusListener(getMainExecutor(), thermalListener);
            reportThermalStatus(power.getCurrentThermalStatus());
        }

        displayListener = new DisplayManager.DisplayListener() {
            @Override public void onDisplayAdded(int displayId) {}
            @Override public void onDisplayRemoved(int displayId) {}
            @Override public void onDisplayChanged(int displayId) { reportDisplayRate(); }
        };
        ((DisplayManager)getSystemService(Context.DISPLAY_SERVICE)).registerDisplayListener(displayListener, null);
        reportDisplayRate();
        headroomHandler.post(headroomPoll);
    }
}
