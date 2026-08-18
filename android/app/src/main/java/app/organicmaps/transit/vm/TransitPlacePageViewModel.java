package app.organicmaps.transit.vm;

import android.app.Application;
import android.text.TextUtils;

import androidx.annotation.NonNull;
import androidx.annotation.Nullable;
import androidx.core.content.ContextCompat;
import androidx.lifecycle.AndroidViewModel;
import androidx.lifecycle.LiveData;
import androidx.lifecycle.MutableLiveData;

import app.organicmaps.sdk.bookmarks.data.MapObject;
import app.organicmaps.sdk.motis.model.Match;
import app.organicmaps.sdk.motis.model.Place;
import app.organicmaps.sdk.motis.model.StopTime;
import app.organicmaps.sdk.motis.model.Stoptimes200Response;
import app.organicmaps.sdk.transit.OnlineTransitService;
import app.organicmaps.sdk.transit.StopDepartures;
import app.organicmaps.sdk.transit.TransitService;
import app.organicmaps.transit.model.StopDepartureGroup;

import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public class TransitPlacePageViewModel extends AndroidViewModel
{
  private static final int DEPARTURES_LIMIT = 8;
  private final MutableLiveData<Match> mSelectedStop = new MutableLiveData<>();
  private final MutableLiveData<MapObject> mSelectedTransitPoi = new MutableLiveData<>();
  private final MutableLiveData<DeparturesUiState> mDepartures = new MutableLiveData<>(DeparturesUiState.empty());
  TransitService mTransitService;

  public TransitPlacePageViewModel(@NonNull Application application)
  {
    super(application);

    mTransitService = new OnlineTransitService(
        "https://api.transitous.org",
        ContextCompat.getMainExecutor(application)
    );
  }

  @NonNull
  private List<DeparturesUiState.DepartureItem> mapDepartures(@NonNull Match stop, @NonNull Stoptimes200Response response)
  {
    List<StopTime> stopTimes = response.getStopTimes();
    if (stopTimes == null || stopTimes.isEmpty())
      return Collections.emptyList();

    List<DeparturesUiState.DepartureItem> result = new ArrayList<>();

    for (StopTime stopTime : stopTimes)
    {
      if (stopTime.getCancelled() || stopTime.getTripCancelled())
      {
        continue;
      }

      Place place = stopTime.getPlace();

      String line = firstNoneEmpty(
          stopTime.getMode() == null ? "" : stopTime.getMode().toString(),
          stopTime.getDisplayName(),
          stopTime.getRouteShortName(),
          stopTime.getTripShortName()
      );

      String mode = stopTime.getMode().toString();

      String direction = firstNoneEmpty(
          stopTime.getHeadsign(),
          stopTime.getRouteLongName()
      );

      String platform = place == null ? null : firstNullableNoneEmpty(place.getTrack(), place.getScheduledTrack());

      result.add(new DeparturesUiState.DepartureItem(
          stop,
          line,
          mode,
          direction,
          platform,
          place.getScheduledDeparture(),
          place.getDeparture(),
          stopTime.getRouteColor(),
          stopTime.getRouteTextColor(),
          stopTime.getTripId(),
          stopTime.getBikesAllowed()
      ));
    }

    return result;
  }

  @NonNull
  private static String firstNoneEmpty(@NonNull String fallback, @Nullable String... strings)
  {
    if (strings != null)
    {
      for (String string : strings)
      {
        if (!TextUtils.isEmpty(string))
          return string;
      }
    }

    return fallback;
  }

  @Nullable
  private static String firstNullableNoneEmpty(@Nullable String... strings)
  {
    if (strings != null)
    {
      for (String string : strings)
      {
        if (!TextUtils.isEmpty(string))
          return string;
      }
    }

    return null;
  }

  @Nullable
  private static <T> T firstNonNull(@Nullable T... params)
  {
    if (params != null)
    {
      for (T param : params)
      {
        if (param != null)
          return param;
      }
    }

    return null;
  }

  public void setSelectedStop(@NonNull Match stop)
  {
    mSelectedTransitPoi.setValue(null);
    mSelectedStop.setValue(stop);

    loadDepartures(stop, true);
  }

  public void clearSelectedStop()
  {
    mSelectedStop.setValue(null);
    mDepartures.setValue(DeparturesUiState.empty());
  }

  public boolean hasSelectedStop()
  {
    return mSelectedStop.getValue() != null;
  }

  public boolean isSelectedTransitStop(@Nullable MapObject mapObject)
  {
    Match selectedStop = mSelectedStop.getValue();

    if (selectedStop == null || mapObject == null)
      return false;

    if (selectedStop.getLat() == null || selectedStop.getLon() == null)
      return false;

    double stopLat = selectedStop.getLat().doubleValue();
    double stopLon = selectedStop.getLon().doubleValue();

    return sameCoordinate(stopLat, mapObject.getLat()) && sameCoordinate(stopLon, mapObject.getLon());
  }

  private static boolean sameCoordinate(double a, double b)
  {
    return Math.abs(a - b) < 0.00001;
  }

  public LiveData<DeparturesUiState> getDepartures()
  {
    return mDepartures;
  }

  private void loadDeparturesNearby(double lat, double lon, boolean showLoading)
  {
    if (showLoading)
      mDepartures.setValue(DeparturesUiState.loading());

    mTransitService.closestStopTimes(lat, lon, DEPARTURES_LIMIT)
        .thenApply(this::mapNearbyDepartures)
        .thenApply(DeparturesUiState::success)
        .onSuccess(mDepartures::setValue)
        .onFailure(error -> mDepartures.setValue(
            (DeparturesUiState.error(error.getMessage() == null ? "" : error.getMessage())))
        );
  }

  private List<StopDepartureGroup> mapNearbyDepartures(
      @NonNull List<StopDepartures> stops)
  {
    List<StopDepartureGroup> result = new ArrayList<>();

    for (StopDepartures stop : stops)
      result.add(new StopDepartureGroup(stop.stop(), mapDepartures(stop.stop(), stop.departures())));

    return result;
  }

  private void loadDepartures(@NonNull Match stop, boolean showLoading)
  {
    String stopId = stop.getId();
    if (TextUtils.isEmpty(stopId))
    {
      mDepartures.setValue(DeparturesUiState.empty());
      return;
    }

    if (showLoading)
      mDepartures.setValue(DeparturesUiState.loading());

    mTransitService.stopTimes(stopId, DEPARTURES_LIMIT)
            .thenApply(response -> List.of(new StopDepartureGroup(stop, mapDepartures(stop, response))))
            .thenApply(DeparturesUiState::success)
            .onSuccess(mDepartures::setValue)
            .onFailure(error -> mDepartures.setValue(
                (DeparturesUiState.error(error.getMessage() == null ? "" : error.getMessage())))
            );
  }

  public void reloadDepartures()
  {
    Match stop = mSelectedStop.getValue();
    if (stop != null)
    {
      loadDepartures(stop, false);
      return;
    }

    MapObject poi = mSelectedTransitPoi.getValue();
    if (poi != null)
      loadDeparturesNearby(poi.getLat(), poi.getLon(), false);
  }

  public void setSelectedTransitPoi(@NonNull MapObject mapObject)
  {
    mSelectedStop.setValue(null);
    mSelectedTransitPoi.setValue(mapObject);

    loadDeparturesNearby(mapObject.getLat(), mapObject.getLon(), true);
  }
}
