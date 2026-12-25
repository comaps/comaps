package app.organicmaps.sdk.maplayer.indoor;

import androidx.annotation.NonNull;

public interface IndoorLevelsListener
{
  void onIndoorLevelsChanged(@NonNull double[] levels, double activeLevel);
}
