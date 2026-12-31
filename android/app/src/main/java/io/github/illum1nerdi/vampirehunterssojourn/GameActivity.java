package io.github.illum1nerdi.vampirehunterssojourn;

import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageInstaller;
import android.content.pm.PackageManager;
import android.content.pm.Signature;
import android.os.Build;
import android.os.Bundle;
import android.util.Log;

import org.libsdl.app.SDLActivity;

import java.io.ByteArrayInputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.security.cert.CertificateFactory;
import java.security.cert.X509Certificate;

/** SDL's activity, which runs the game in src/main.c. */
public class GameActivity extends SDLActivity {
    /** For tests, in a debug build: am start ... --es args "--no-crt" */
    @Override
    protected String[] getArguments() {
        boolean debug = (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0;
        String args = debug ? getIntent().getStringExtra("args") : null;
        return args == null || args.isEmpty() ? new String[0] : args.split(" ");
    }

    /* ---- updates: src/platform/fetch.c and update.c call these ---- */

    private static final String TAG = "VampireHuntersSojourn";
    private static final String ANSWER = "io.github.illum1nerdi.vampirehunterssojourn.INSTALL_ANSWER";

    /** How many bytes are there. False if it should stop. */
    private static native boolean fetched(int got);

    /** Android did not install the update; hisChoice if the player said no. */
    private static native void notInstalled(boolean hisChoice);

    /** Gets a file. Takes a while, so never on the main thread. */
    static boolean fetch(String url, String path, String agent, int most) {
        HttpURLConnection connection = null;
        try {
            connection = (HttpURLConnection) new URL(url).openConnection();
            connection.setConnectTimeout(10000);
            connection.setReadTimeout(15000);
            connection.setRequestProperty("User-Agent", agent);
            if (connection.getResponseCode() != 200) return false;
            byte[] part = new byte[65536];
            int got = 0;
            try (InputStream in = connection.getInputStream(); FileOutputStream out = new FileOutputStream(path)) {
                for (int n; (n = in.read(part)) >= 0; ) {
                    if (n > most - got) return false;
                    out.write(part, 0, n);
                    if (!fetched(got += n)) return false;
                }
                out.getFD().sync();
            }
            return true;
        } catch (IOException | RuntimeException e) {
            Log.i(TAG, "Not fetched: " + e);
            return false;
        } finally {
            if (connection != null) connection.disconnect();
        }
    }

    /** Not a build signed with a PC's debug key: no release has that key, so none could replace it. */
    @SuppressWarnings("deprecation")
    boolean mayUpdate(String unused) {
        try {
            Signature[] signers = getPackageManager().getPackageInfo(getPackageName(), PackageManager.GET_SIGNATURES).signatures;
            X509Certificate key = (X509Certificate) CertificateFactory.getInstance("X.509")
                    .generateCertificate(new ByteArrayInputStream(signers[0].toByteArray()));
            return !key.getSubjectX500Principal().getName().contains("CN=Android Debug");
        } catch (Exception e) {
            return false;
        }
    }

    /** Hands the downloaded app to Android, which checks its key and asks the player. */
    boolean install(String path) {
        PackageInstaller installer = getPackageManager().getPackageInstaller();
        int id = -1;
        try {
            PackageInstaller.SessionParams params = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
            params.setAppPackageName(getPackageName()); // it can only be this app
            File file = new File(path);
            id = installer.createSession(params);
            try (PackageInstaller.Session session = installer.openSession(id)) {
                try (InputStream in = new FileInputStream(file); OutputStream out = session.openWrite("game", 0, file.length())) {
                    byte[] part = new byte[65536];
                    for (int n; (n = in.read(part)) >= 0; ) out.write(part, 0, n);
                    session.fsync(out);
                }
                Intent answer = new Intent(ANSWER).setPackage(getPackageName());
                int flags = PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0);
                session.commit(PendingIntent.getBroadcast(this, id, answer, flags).getIntentSender());
            }
            return true;
        } catch (IOException | RuntimeException e) {
            Log.w(TAG, "Not installed", e);
            if (id >= 0) {
                try {
                    installer.abandonSession(id);
                } catch (RuntimeException ignored) {
                    // it is gone already
                }
            }
            return false;
        }
    }

    private final BroadcastReceiver installAnswer = new BroadcastReceiver() {
        @Override
        @SuppressWarnings("deprecation")
        public void onReceive(Context context, Intent intent) {
            int status = intent.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
            if (status == PackageInstaller.STATUS_SUCCESS) return;
            if (status == PackageInstaller.STATUS_PENDING_USER_ACTION) {
                Intent question = intent.getParcelableExtra(Intent.EXTRA_INTENT);
                try {
                    startActivity(question);
                    return;
                } catch (RuntimeException e) {
                    Log.w(TAG, "Android can't ask", e);
                }
            }
            Log.w(TAG, "Not installed: " + status + " " + intent.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE));
            notInstalled(status == PackageInstaller.STATUS_FAILURE_ABORTED);
        }
    };

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        IntentFilter filter = new IntentFilter(ANSWER);
        if (Build.VERSION.SDK_INT >= 33) registerReceiver(installAnswer, filter, Context.RECEIVER_NOT_EXPORTED);
        else registerReceiver(installAnswer, filter);
    }

    /** SDL calls this when the game has ended. Takes it off the list of recent apps too. */
    @Override
    public void finish() {
        finishAndRemoveTask();
    }

    @Override
    protected void onDestroy() {
        unregisterReceiver(installAnswer);
        super.onDestroy();
        /* The game's memory would live on, and a new start would find the old game in it. */
        if (isFinishing()) System.exit(0);
    }
}
