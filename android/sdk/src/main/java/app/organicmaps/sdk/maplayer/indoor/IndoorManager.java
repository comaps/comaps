package app.organicmaps.sdk.maplayer.indoor;

import androidx.annotation.NonNull;
import java.text.NumberFormat;

public class IndoorManager
{
  @NonNull
  private final OnIndoorLevelsChangedListener mListener = new OnIndoorLevelsChangedListener();

  public void initialize()
  {
    nativeAddListener(mListener);
  }

  public void setLevelsListener(@NonNull IndoorLevelsListener listener)
  {
    mListener.setListener(listener);
  }

  public void removeLevelsListener()
  {
    mListener.setListener(null);
  }

  public static boolean toggleLevel(double level)
  {
    return nativeToggleLevel(level);
  }

  @NonNull
  public static double[] getViewportLevels()
  {
    return nativeGetViewportLevels();
  }

  public static double getActiveLevel()
  {
    return nativeGetActiveLevel();
  }

  public static boolean isOutdoors()
  {
    return nativeIsOutdoors();
  }

  public static boolean isEnabled()
  {
    return nativeIsEnabled();
  }

  public static void setEnabled(boolean enabled)
  {
    nativeSetEnabled(enabled);
  }

  /**
   * @param level A floor number, half-steps allowed
   * @return The floor as the device locale writes it, like "-1" or "1,5"
   */
  @NonNull
  public static String formatLevel(double level)
  {
    final NumberFormat format = NumberFormat.getNumberInstance();
    format.setMinimumFractionDigits(0);
    format.setMaximumFractionDigits(1);
    return format.format(level);
  }

  private static native void nativeAddListener(@NonNull OnIndoorLevelsChangedListener listener);
  private static native boolean nativeToggleLevel(double level);
  @NonNull
  private static native double[] nativeGetViewportLevels();
  private static native double nativeGetActiveLevel();
  private static native boolean nativeIsOutdoors();
  private static native boolean nativeIsEnabled();
  private static native void nativeSetEnabled(boolean enabled);
}
