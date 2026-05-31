package app.organicmaps.transit.vm;

import java.util.List;

import app.organicmaps.sdk.motis.model.Match;

public class TransitPageUiState
{
  public final String query;
  public final boolean isLoading;
  public final List<Match> stops;
  public final String errorMessage;


  public TransitPageUiState(String query, boolean isLoading, List<Match> stops, String errorMessage) {
    this.query = query;
    this.isLoading = isLoading;
    this.stops = stops;
    this.errorMessage = errorMessage;
  }

  public static TransitPageUiState initial()
  {
    return new TransitPageUiState("", false, null, null);
  }

  public TransitPageUiState withQuery(String q)
  {
    return new TransitPageUiState(q, this.isLoading, this.stops, null);
  }

  public TransitPageUiState loading()
  {
    return new TransitPageUiState(this.query, true, this.stops, null);
  }

  public TransitPageUiState success(List<Match> stops)
  {
    return new TransitPageUiState(this.query, false, stops, null);
  }

  public TransitPageUiState error(String errorMessage)
  {
    return new TransitPageUiState(this.query, false, null, errorMessage);
  }
}
