package com.moyuan.deckbuilder;

import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.os.Build;
import android.os.Bundle;
import android.view.View;
import android.view.WindowManager;

import org.cocos2dx.lib.Cocos2dxActivity;

/** 安卓入口，处理全屏显示和玩家主动发起的邀请复制、粘贴。 */
public class AppActivity extends Cocos2dxActivity {

    private static ClipboardManager clipboard() {
        Context context = Cocos2dxActivity.getContext();
        return context == null ? null :
                (ClipboardManager) context.getSystemService(Context.CLIPBOARD_SERVICE);
    }

    public static boolean copyRoomText(String text) {
        if (text == null || text.isEmpty()) return false;
        try {
            ClipboardManager cb = clipboard();
            if (cb == null) return false;
            cb.setPrimaryClip(ClipData.newPlainText("墨渊", text));
            return true;
        } catch (RuntimeException unavailable) {
            return false;
        }
    }

    // 只在玩家点粘贴时读取一段纯文本，不解析剪贴板内的 URI。
    public static String readRoomText() {
        try {
            ClipboardManager cb = clipboard();
            ClipData data = cb == null ? null : cb.getPrimaryClip();
            if (data == null || data.getItemCount() != 1) return "";
            CharSequence text = data.getItemAt(0).getText();
            return text == null || text.length() > 512 ? "" : text.toString();
        } catch (RuntimeException unavailable) {
            return "";
        }
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        // 游戏里不需要引擎的虚拟按键。
        super.setEnableVirtualButton(false);
        super.onCreate(savedInstanceState);

        // 从桌面图标重新进入时，系统可能复用之前的任务：直接返回，避免重开一局。
        if (!isTaskRoot()) {
            return;
        }

        // 玩的时候不要自动锁屏。
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        // 刘海屏：允许画面延伸到刘海区域。
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            WindowManager.LayoutParams lp = getWindow().getAttributes();
            lp.layoutInDisplayCutoutMode =
                    WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(lp);
        }
        HideSystemBars();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) {
            HideSystemBars();
        }
    }

    /** 沉浸式全屏：状态栏、导航栏都收起来，从屏幕边缘滑动才临时出现。 */
    private void HideSystemBars() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.KITKAT) {
            getWindow().getDecorView().setSystemUiVisibility(
                    View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                            | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                            | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                            | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                            | View.SYSTEM_UI_FLAG_FULLSCREEN
                            | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
        }
    }
}
