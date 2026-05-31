package app.organicmaps.transit.ui;

import androidx.core.content.ContextCompat;
import androidx.core.view.ViewCompat;
import androidx.lifecycle.ViewModelProvider;

import android.net.Uri;
import android.os.Bundle;

import androidx.annotation.NonNull;
import androidx.annotation.Nullable;
import androidx.fragment.app.Fragment;
import androidx.recyclerview.widget.LinearLayoutManager;
import androidx.recyclerview.widget.RecyclerView;

import android.text.Editable;
import android.text.TextWatcher;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.EditorInfo;

import com.google.android.material.appbar.AppBarLayout;
import com.google.android.material.imageview.ShapeableImageView;
import com.google.android.material.progressindicator.CircularProgressIndicator;
import com.google.android.material.textfield.TextInputEditText;

import app.organicmaps.MwmActivity;
import app.organicmaps.R;
import app.organicmaps.sdk.Framework;
import app.organicmaps.sdk.Map;
import app.organicmaps.sdk.api.RequestType;
import app.organicmaps.sdk.motis.model.Match;
import app.organicmaps.sdk.search.SearchEngine;
import app.organicmaps.sdk.transit.OnlineTransitService;
import app.organicmaps.sdk.transit.TransitService;
import app.organicmaps.transit.vm.TransitPageViewModel;
import app.organicmaps.transit.vm.TransitPageViewModelFactory;
import app.organicmaps.util.WindowInsetUtils;
import app.organicmaps.widget.PlaceholderView;

public class TransitPageFragment extends Fragment
{
  public TransitPageFragment()
  {
    super(R.layout.fragment_transit_page);
  }

  private TransitPageViewModel mViewModel;
  private TransitPageAdapter mAdapter;

  @Override
  public void onViewCreated(@NonNull View view, @Nullable Bundle savedInstanceBundle)
  {
    AppBarLayout transitAppBar = view.findViewById(R.id.transit_app_bar);
    ViewCompat.setOnApplyWindowInsetsListener(transitAppBar, WindowInsetUtils.PaddingInsetsListener.excludeBottom());

    TextInputEditText queryEditText = view.findViewById(R.id.query);
    CircularProgressIndicator progressIndicator = view.findViewById(R.id.progress);
    RecyclerView transitStopsRecyclerView = view.findViewById(R.id.rv__tp_stops);

    PlaceholderView placeholder = view.findViewById(R.id.phv__tp_empty);
    ShapeableImageView backButton = view.findViewById(R.id.back);
    ShapeableImageView clearButton = view.findViewById(R.id.clear);

    mAdapter = new TransitPageAdapter(this::onStopClicked);
    transitStopsRecyclerView.setLayoutManager(new LinearLayoutManager(requireContext()));
    transitStopsRecyclerView.setAdapter(mAdapter);

    // TODO(@NoelClick): Use either offline or online data
    TransitService repository = new OnlineTransitService("https://api.transitous.org/",
        ContextCompat.getMainExecutor(requireContext()));

    TransitPageViewModelFactory factory = new TransitPageViewModelFactory(repository);
    mViewModel = new ViewModelProvider(this, factory).get(TransitPageViewModel.class);

    queryEditText.addTextChangedListener(new TextWatcher() {
      @Override
      public void beforeTextChanged(CharSequence charSequence, int i, int i1, int i2)
      {}

      @Override
      public void onTextChanged(CharSequence charSequence, int i, int i1, int i2)
      {
        mViewModel.onQueryChanged(charSequence == null ? "" : charSequence.toString());
      }

      @Override
      public void afterTextChanged(Editable editable)
      {}
    });

    queryEditText.setOnEditorActionListener((v, actionId, event) -> {
      if (actionId != EditorInfo.IME_ACTION_SEARCH)
        return false;

      mViewModel.onSearchClicked();
      return true;
    });

    clearButton.setOnClickListener(v -> queryEditText.setText(""));

    backButton.setOnClickListener(v ->
    {
      MwmActivity activity = (MwmActivity) requireActivity();
      activity.getSupportFragmentManager().popBackStack();
      activity.hideFullscreenFragment();
    });

    mViewModel.getUiState().observe(getViewLifecycleOwner(), state ->
    {
      progressIndicator.setVisibility(state.isLoading ? View.VISIBLE : View.GONE);

      boolean hasError = state.errorMessage != null && !state.errorMessage.isEmpty();
      boolean hasStops = state.stops != null && !state.stops.isEmpty();

      placeholder.setVisibility(hasError || !hasStops ? View.VISIBLE : View.GONE);
      transitStopsRecyclerView.setVisibility(hasStops ? View.VISIBLE : View.GONE);

      if (hasError)
      {
        placeholder.setContent(R.string.error_search_transit_stop, R.string.error_search_transit_stop, R.drawable.ic_error_white);
      }
      else if (!hasStops)
      {
        placeholder.setContent(R.string.search_transit_stop, R.string.search_transit_stop, app.organicmaps.sdk.R.drawable.ic_route_planning_train);
      }

      mAdapter.submitList(state.stops);
    });
  }

  @Override
  public View onCreateView(@NonNull LayoutInflater inflater, @Nullable ViewGroup container,
                           @Nullable Bundle savedInstanceState)
  {
    return inflater.inflate(R.layout.fragment_transit_page, container, false);
  }

  private void onStopClicked(@NonNull Match stop)
  {
    double lat = stop.getLat().doubleValue();
    double lon = stop.getLon().doubleValue();
    String name = stop.getName();

    Uri uri = Uri.parse("geo:" + lat + "," + lon + "?q=" + lat + "," + lon + "(" + Uri.encode(name) + ")");

    if (Framework.nativeParseAndSetApiUrl(uri.toString()) == RequestType.MAP)
    {
      SearchEngine.INSTANCE.cancelInteractiveSearch();

      MwmActivity activity =  (MwmActivity) requireActivity();
      activity.hideFullscreenFragment();

      Map.executeMapApiRequest();
    }
  }
}