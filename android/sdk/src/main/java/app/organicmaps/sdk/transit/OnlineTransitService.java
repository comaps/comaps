package app.organicmaps.sdk.transit;

import androidx.annotation.Nullable;

import app.organicmaps.sdk.motis.api.GeocodeApi;
import app.organicmaps.sdk.motis.api.TimetableApi;
import app.organicmaps.sdk.motis.invoker.ApiCallback;
import app.organicmaps.sdk.motis.invoker.ApiClient;
import app.organicmaps.sdk.motis.invoker.ApiException;
import app.organicmaps.sdk.motis.model.Itinerary;
import app.organicmaps.sdk.motis.model.LocationType;
import app.organicmaps.sdk.motis.model.Match;
import app.organicmaps.sdk.motis.model.Stoptimes200Response;
import app.organicmaps.sdk.util.concurrency.AsyncResult;

import java.math.BigDecimal;
import java.time.OffsetDateTime;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import java.util.concurrent.Executor;

public class OnlineTransitService implements TransitService {

  private final GeocodeApi geocodeApi;
  private final TimetableApi timetableApi;
  private final Executor executor;

  public OnlineTransitService(String baseUrl, Executor executor) {
    ApiClient client = new ApiClient();
    client.setBasePath(baseUrl);
    client.addDefaultHeader("User-Agent", "CoMaps Android debug transit prototype; Contact: https://codeberg.org/comaps/comaps");

    this.geocodeApi = new GeocodeApi(client);
    this.timetableApi = new TimetableApi(client);
    this.executor = executor;
  }

  @Override
  public AsyncResult<List<Match>> geocodeStops(String text, double placeBiasLat, double placeBiasLon, @Nullable LocationType type)
  {
    AsyncResult<List<Match>> result = new AsyncResult<>(executor);

    try
    {
      List<LocationType> typeList = null;
      if (type != null)
        typeList = List.of(type);

      geocodeApi.geocode(text)
          .place(placeBiasLat + "," + placeBiasLon)
          .placeBias(BigDecimal.valueOf(5))
          .type(typeList)
          .executeAsync(new ApiCallback<>()
          {
            @Override
            public void onSuccess(List<Match> matches,
                                  int statusCode,
                                  Map<String, List<String>> headers) {
              result.complete(matches);
            }

            @Override
            public void onFailure(ApiException e,
                                  int statusCode,
                                  Map<String, List<String>> headers) {
              result.fail(e);
            }

            @Override public void onUploadProgress(long b,long c,boolean d){}
            @Override public void onDownloadProgress(long b,long c,boolean d){}
          });
    }
    catch (ApiException e)
    {
      result.fail(e);
    }
    return result;
  }

  @Override
  public AsyncResult<List<Match>> reverseGeocodeStops(double lat, double lon) {

    AsyncResult<List<Match>> result = new AsyncResult<>(executor);

    try
    {
      geocodeApi.reverseGeocode(lat + ", " + lon)
          .type(List.of(LocationType.STOP))
          .executeAsync(new ApiCallback<>() {
            @Override
            public void onSuccess(List<Match> matches,
                                  int statusCode,
                                  Map<String, List<String>> headers) {
              result.complete(matches);
            }

            @Override
            public void onFailure(ApiException e,
                                  int statusCode,
                                  Map<String, List<String>> headers) {
              result.fail(e);
            }

            @Override public void onUploadProgress(long b,long c,boolean d){}
            @Override public void onDownloadProgress(long b,long c,boolean d){}
          });
    } catch (ApiException e)
    {
      result.fail(e);
    }
    return result;
  }

  @Override
  public AsyncResult<Stoptimes200Response> stopTimes(String stopId, int limit) {

    AsyncResult<Stoptimes200Response> result = new AsyncResult<>(executor);

    try {
      timetableApi.stoptimes()
          .stopId(stopId)
          .n(limit)
          .time(OffsetDateTime.now())
          .executeAsync(new ApiCallback<>() {

            @Override
            public void onSuccess(Stoptimes200Response response,
                                  int statusCode,
                                  Map<String, List<String>> headers) {
              result.complete(response);
            }

            @Override
            public void onFailure(ApiException e,
                                  int statusCode,
                                  Map<String, List<String>> headers) {
              result.fail(e);
            }

            @Override public void onUploadProgress(long b,long c,boolean d){}
            @Override public void onDownloadProgress(long b,long c,boolean d){}
          });
    } catch (ApiException e) {
      result.fail(e);
    }

    return result;
  }

  @Override
  public AsyncResult<List<StopDepartures>> closestStopTimes(double lat, double lon, int limit)
  {
    return reverseGeocodeStops(lat, lon)
      .thenCompose(matches -> {
        if (matches.isEmpty())
          throw new RuntimeException("No stops found.");

        List<AsyncResult<StopDepartures>> requests = new ArrayList<>();

        int perStopLimit = Math.max(2, limit / matches.size());

        for (Match stop : matches)
        {
          requests.add(stopTimes(stop.getId(), perStopLimit)
              .thenApply(response -> new StopDepartures(stop, response)));
        }

        return AsyncResult.all(executor, requests);
      });
  }

  @Override
  public AsyncResult<Stoptimes200Response> closestStopWithTimes(
      double lat, double lon, int limit) {

    return reverseGeocodeStops(lat, lon)
        .thenApply(matches -> {
          if (matches.isEmpty()) {
            throw new RuntimeException("No stops found");
          }
          return matches.get(0).getId();
        })
        .thenCompose(stopId -> stopTimes(stopId, limit));
  }

  @Override
  public AsyncResult<Itinerary> tripById(String tripId)
  {
    AsyncResult<Itinerary> result = new AsyncResult<>(executor);

    try {
      timetableApi.trip(tripId)
          .executeAsync(new ApiCallback<>() {
            @Override
            public void onFailure(ApiException e, int statusCode, Map<String, List<String>> responseHeaders)
            {
              result.fail(e);
            }

            @Override
            public void onSuccess(Itinerary response, int statusCode, Map<String, List<String>> responseHeaders)
            {
              result.complete(response);
            }

            @Override public void onUploadProgress(long bytesWritten, long contentLength, boolean done) {}
            @Override public void onDownloadProgress(long bytesRead, long contentLength, boolean done) {}
          });
    } catch (ApiException e) {
      result.fail(e);
    }

    return result;
  }
}

