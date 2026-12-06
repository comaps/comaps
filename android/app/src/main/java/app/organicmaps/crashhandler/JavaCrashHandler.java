package app.organicmaps.crashhandler;

import android.content.Context;
import android.content.Intent;
import android.util.Log;
import androidx.annotation.Keep;
import androidx.annotation.NonNull;
import java.io.BufferedWriter;
import java.io.File;
import java.io.FileOutputStream;
import java.io.OutputStreamWriter;

public class JavaCrashHandler implements Thread.UncaughtExceptionHandler
{
  private static final String TAG = JavaCrashHandler.class.getSimpleName();

  private final Context context;
  private final String reportPath;
  private final Thread.UncaughtExceptionHandler delegate;
  private boolean isCrashing = false;

  public JavaCrashHandler(Context context, String reportPath, Thread.UncaughtExceptionHandler delegate)
  {
    this.context = context;
    this.reportPath = reportPath;
    this.delegate = delegate;
  }

  @Override
  @Keep
  public void uncaughtException(@NonNull Thread t, @NonNull Throwable e)
  {
    if (isCrashing) {
      delegate.uncaughtException(t, e);
      return;
    }
    isCrashing = true;

    try
    {
      File report = new File(reportPath);
      try (BufferedWriter fileWriter = new BufferedWriter(new OutputStreamWriter(new FileOutputStream(report))))
      {
        fileWriter.write(Log.getStackTraceString(e));
      }

      Intent i = new Intent(context, CrashHandlerActivity.class);
      i.setFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
      context.startActivity(i);
      Log.d(TAG, "successfully handled crash");
    }
    catch (Throwable ex)
    {
      Log.e(TAG, "failed to report an unhandled exception", ex);
    }
    finally
    {
      delegate.uncaughtException(t, e);
    }
  }
}
