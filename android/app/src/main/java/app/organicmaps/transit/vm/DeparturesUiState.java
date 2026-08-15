package app.organicmaps.transit.vm;

import androidx.annotation.NonNull;
import androidx.annotation.Nullable;

import app.organicmaps.sdk.motis.model.Match;

import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public class DeparturesUiState
{
  public final boolean isLoading;

  @Nullable
  public final String errorMessage;

  @NonNull
  public final List<DepartureItem> departures;

  private DeparturesUiState(boolean isLoading,
                            @Nullable String errorMessage,
                            @NonNull List<DepartureItem> departures)
  {
    this.isLoading = isLoading;
    this.errorMessage = errorMessage;
    this.departures = departures;
  }

  @NonNull
  public static DeparturesUiState empty()
  {
    return new DeparturesUiState(false, null, Collections.emptyList());
  }

  @NonNull
  public static DeparturesUiState loading()
  {
    return new DeparturesUiState(true, null, Collections.emptyList());
  }

  @NonNull
  public static DeparturesUiState error(@NonNull String errorMessage)
  {
    return new DeparturesUiState(false, errorMessage, Collections.emptyList());
  }

  @NonNull
  public static DeparturesUiState success(@NonNull List<DepartureItem> departures)
  {
    return new DeparturesUiState(false, null, new ArrayList<>(departures));
  }

  public boolean hasDepartures()
  {
    return !departures.isEmpty();
  }

  public static class DepartureItem
  {
    @NonNull
    public final Match stop;

    @NonNull
    public final String line;

    @NonNull
    public final String mode;

    @NonNull
    public final String direction;

    @NonNull
    public final String time;

    @NonNull
    public final String platform;

    @Nullable
    public final String routeColor;

    @Nullable
    public final String routeTextColor;

    @Nullable
    public final String tripId;

    @Nullable
    public final Boolean bikesAllowed;

    public DepartureItem(@NonNull Match stop,
                         @NonNull String line,
                         @NonNull String mode,
                         @NonNull String direction,
                         @NonNull String time,
                         @NonNull String platform,
                         @Nullable String routeColor,
                         @Nullable String routeTextColor,
                         @Nullable String tripId,
                         @Nullable Boolean bikesAllowed
    )
    {
      this.stop = stop;
      this.line = line;
      this.mode = mode;
      this.direction = direction;
      this.time = time;
      this.platform = platform;
      this.routeColor = routeColor;
      this.routeTextColor = routeTextColor;
      this.tripId = tripId;
      this.bikesAllowed = bikesAllowed;
    }
  }

}
