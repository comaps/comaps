package app.organicmaps.transit.vm;

import androidx.annotation.NonNull;
import androidx.annotation.Nullable;

import app.organicmaps.sdk.motis.model.Match;
import app.organicmaps.transit.model.StopDepartureGroup;

import java.time.OffsetDateTime;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public class DeparturesUiState
{
  public final boolean isLoading;

  @Nullable
  public final String errorMessage;

  @NonNull
  public final List<StopDepartureGroup> departures;

  private DeparturesUiState(boolean isLoading,
                            @Nullable String errorMessage,
                            @NonNull List<StopDepartureGroup> departures)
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
  public static DeparturesUiState success(@NonNull List<StopDepartureGroup> departures)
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
    public final String platform;

    @Nullable
    public final OffsetDateTime scheduledDeparture;

    @Nullable
    public final OffsetDateTime departure;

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
                         @NonNull String platform,
                         @Nullable OffsetDateTime scheduledDeparture,
                         @Nullable OffsetDateTime departure,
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
      this.platform = platform;
      this.scheduledDeparture = scheduledDeparture;
      this.departure = departure;
      this.routeColor = routeColor;
      this.routeTextColor = routeTextColor;
      this.tripId = tripId;
      this.bikesAllowed = bikesAllowed;
    }
  }

}
