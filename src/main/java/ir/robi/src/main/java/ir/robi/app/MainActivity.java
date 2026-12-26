package ir.robi.app;

import android.app.Activity;
import android.content.SharedPreferences;
import android.media.MediaPlayer;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.widget.*;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.Scanner;
import org.json.JSONObject;

public class MainActivity extends Activity {
    private final Handler ui = new Handler(Looper.getMainLooper());
    private TextView text, status;
    private String ip = "", token = "";
    private long last = -1, newest = 0;
    private MediaPlayer player;
    private boolean active = false;

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        SharedPreferences p = getPreferences(MODE_PRIVATE);
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(32, 64, 32, 32);

        EditText ipBox = new EditText(this);
        ipBox.setHint("IP روبی");
        ipBox.setText(p.getString("ip", ""));
        EditText tokenBox = new EditText(this);
        tokenBox.setHint("API Token");
        tokenBox.setText(p.getString("token", ""));
        Button connect = new Button(this);
        connect.setText("اتصال");
        status = new TextView(this);
        text = new TextView(this);
        text.setTextSize(22);
        ScrollView scroll = new ScrollView(this);
        scroll.addView(text);

        root.addView(ipBox);
        root.addView(tokenBox);
        root.addView(connect);
        root.addView(status);
        root.addView(scroll);
        setContentView(root);

        connect.setOnClickListener(v -> {
            ip = ipBox.getText().toString().trim();
            token = tokenBox.getText().toString().trim();
            p.edit().putString("ip", ip).putString("token", token).apply();
            last = -1;
            if (!active) { active = true; new Thread(this::poll).start(); }
        });
    }

    // هر ثانیه وضعیت روبی را می‌خواند
    private void poll() {
        while (active) {
            try {
                HttpURLConnection c = (HttpURLConnection) new URL("http://" + ip + "/api/state").openConnection();
                c.setRequestProperty("X-API-Token", token);
                c.setConnectTimeout(5000);
                c.setReadTimeout(5000);
                if (c.getResponseCode() != 200) throw new Exception("HTTP " + c.getResponseCode());
                try (InputStream in = c.getInputStream(); Scanner s = new Scanner(in, "UTF-8").useDelimiter("\\A")) {
                    JSONObject o = new JSONObject(s.next());
                    String say = o.optString("text");
                    long id = o.optLong("audio");
                    ui.post(() -> {
                        status.setText("وصل شد");
                        text.setText(say);
                        if (last < 0 || id < last) last = id;
                        newest = id;
                        playNext();
                    });
                }
            } catch (Exception e) {
                ui.post(() -> status.setText("خطا: " + e.getMessage()));
            }
            try { Thread.sleep(1000); } catch (InterruptedException e) { return; }
        }
    }

    private void playNext() {
        if (player != null || last < 0 || last >= newest) return;
        if (newest - last > 3) last = newest - 3;
        last++;
        player = new MediaPlayer();
        try {
            player.setDataSource("http://" + ip + "/audio?t=" + Uri.encode(token) + "&id=" + last);
            player.setOnPreparedListener(MediaPlayer::start);
            player.setOnCompletionListener(m -> finishSound());
            player.setOnErrorListener((m, what, extra) -> { finishSound(); return true; });
            player.prepareAsync();
        } catch (Exception e) {
            finishSound();
        }
    }

    private void finishSound() {
        if (player != null) { player.release(); player = null; }
        playNext();
    }

    @Override
    protected void onDestroy() {
        active = false;
        if (player != null) player.release();
        super.onDestroy();
    }
}
