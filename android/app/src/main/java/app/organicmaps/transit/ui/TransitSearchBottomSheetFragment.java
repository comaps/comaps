package app.organicmaps.transit.ui;

import android.app.Dialog;
import android.os.Bundle;
import android.text.Editable;
import android.text.TextUtils;
import android.text.TextWatcher;
import android.view.KeyEvent;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.view.inputmethod.EditorInfo;

import androidx.annotation.NonNull;
import androidx.annotation.Nullable;
import androidx.core.content.ContextCompat;
import androidx.core.view.WindowCompat;
import androidx.core.view.WindowInsetsControllerCompat;
import androidx.lifecycle.ViewModelProvider;
import androidx.recyclerview.widget.LinearLayoutManager;
import androidx.recyclerview.widget.RecyclerView;

import com.google.android.material.bottomsheet.BottomSheetBehavior;
import com.google.android.material.bottomsheet.BottomSheetDialog;
import com.google.android.material.bottomsheet.BottomSheetDialogFragment;
import com.google.android.material.imageview.ShapeableImageView;
import com.google.android.material.progressindicator.CircularProgressIndicator;
import com.google.android.material.textfield.TextInputEditText;

import app.organicmaps.MwmActivity;
import app.organicmaps.R;
import app.organicmaps.sdk.bookmarks.data.FeatureId;
import app.organicmaps.sdk.bookmarks.data.MapObject;
import app.organicmaps.sdk.motis.model.Match;
import app.organicmaps.sdk.search.SearchEngine;
import app.organicmaps.sdk.transit.OnlineTransitService;
import app.organicmaps.sdk.transit.TransitService;
import app.organicmaps.transit.vm.TransitPageUiState;
import app.organicmaps.transit.vm.TransitPageViewModel;
import app.organicmaps.transit.vm.TransitPageViewModelFactory;
import app.organicmaps.transit.vm.TransitPlacePageViewModel;
import app.organicmaps.util.InputUtils;
import app.organicmaps.widget.PlaceholderView;

import java.util.Locale;
import java.util.Objects;

public class TransitSearchBottomSheetFragment extends BottomSheetDialogFragment
{
  private static final String TAG = TransitSearchBottomSheetFragment.class.getSimpleName();
  private TransitPageAdapter mAdapter;
  private TransitPageViewModel mViewModel;

  public static TransitSearchBottomSheetFragment newInstance()
  {
    return new TransitSearchBottomSheetFragment();
  }

  @NonNull
  @Override
  public Dialog onCreateDialog(@Nullable Bundle savedInstanceState)
  {
    return new BottomSheetDialog(requireContext(), R.style.MwmTheme_BottomSheetDialog) {
      @Override
      public void onAttachedToWindow()
      {
        super.onAttachedToWindow();

        Window window = Objects.requireNonNull(getWindow());
        WindowInsetsControllerCompat insetsController =
            WindowCompat.getInsetsController(window, window.getDecorView());
        insetsController.setAppearanceLightNavigationBars(false);
      }
    };
  }

  @Nullable
  @Override
  public View onCreateView(@NonNull LayoutInflater inflater,
                           @Nullable ViewGroup container,
                           @Nullable Bundle savedInstanceState)
  {
    return inflater.inflate(R.layout.transit_search_bottom_sheet, container, false);
  }

  @Override
  public void onStart()
  {
    super.onStart();

    BottomSheetBehavior<View> behavior =
        BottomSheetBehavior.from((View) requireView().getParent());

    behavior.setSkipCollapsed(true);
    behavior.setHideable(true);
    behavior.setPeekHeight(getResources().getDimensionPixelSize(R.dimen.transit_bottom_sheet_results_height));
    behavior.setState(BottomSheetBehavior.STATE_EXPANDED);
  }

  @Override
  public void onViewCreated(@NonNull View view, @Nullable Bundle savedInstanceState)
  {
    super.onViewCreated(view, savedInstanceState);

    TextInputEditText queryEditText = view.findViewById(R.id.query);
    CircularProgressIndicator progressIndicator = view.findViewById(R.id.progress);
    RecyclerView transitStopsRecyclerView = view.findViewById(R.id.rv__tp_stops);
    PlaceholderView placeholder = view.findViewById(R.id.phv__tp_empty);

    ShapeableImageView backButton = view.findViewById(R.id.back);

    View clearButton = view.findViewById(R.id.clear);
    if (clearButton == null)
      clearButton = view.findViewById(R.id.clear);

    progressIndicator.setVisibility(View.GONE);

    mAdapter = new TransitPageAdapter(new TransitPageAdapter.Listener() {
      @Override
      public void onStopClicked(@NonNull Match stop)
      {
        TransitSearchBottomSheetFragment.this.onStopClicked(stop);
      }

      @Override
      public void onRouteClicked(@NonNull Match stop)
      {
        TransitSearchBottomSheetFragment.this.onRouteClicked(stop);
      }
    });
    transitStopsRecyclerView.setLayoutManager(new LinearLayoutManager(requireContext()));
    transitStopsRecyclerView.setAdapter(mAdapter);

    TransitService repository = new OnlineTransitService(
        "https://api.transitous.org/",
        ContextCompat.getMainExecutor(requireContext()));

    TransitPageViewModelFactory factory = new TransitPageViewModelFactory(repository);
    mViewModel = new ViewModelProvider(requireActivity(), factory).get(TransitPageViewModel.class);

    queryEditText.addTextChangedListener(new TextWatcher()
    {
      @Override
      public void beforeTextChanged(CharSequence s, int start, int count, int after)
      {}

      @Override
      public void onTextChanged(CharSequence s, int start, int before, int count)
      {
        mViewModel.onQueryChanged(s == null ? "" : s.toString());
      }

      @Override
      public void afterTextChanged(Editable s)
      {}
    });

    TransitPageUiState currentState = mViewModel.getUiState().getValue();
    if (currentState != null && !TextUtils.isEmpty(currentState.query))
    {
      queryEditText.setText(currentState.query);
      queryEditText.setSelection(queryEditText.length());
    }

    queryEditText.setOnEditorActionListener((v, actionId, event) -> {
      boolean isSearchAction = actionId == EditorInfo.IME_ACTION_SEARCH;
      boolean isEnter = event != null
          && event.getAction() == KeyEvent.ACTION_DOWN
          && event.getKeyCode() == KeyEvent.KEYCODE_ENTER;

      if (!isSearchAction && !isEnter)
        return false;

      mViewModel.onSearchClicked();
      InputUtils.hideKeyboard(queryEditText);
      return true;
    });

    if (clearButton != null)
      clearButton.setOnClickListener(v -> queryEditText.setText(""));

    backButton.setOnClickListener(v -> dismiss());

    mViewModel.getUiState().observe(getViewLifecycleOwner(), state -> {
      progressIndicator.setVisibility(state.isLoading ? View.VISIBLE : View.GONE);

      boolean hasError = state.errorMessage != null && !state.errorMessage.isEmpty();
      boolean hasStops = state.stops != null && !state.stops.isEmpty();

      placeholder.setVisibility(hasError || !hasStops ? View.VISIBLE : View.GONE);
      transitStopsRecyclerView.setVisibility(hasStops ? View.VISIBLE : View.GONE);

      if (hasError)
      {
        placeholder.setContent(
            R.string.error_search_transit_stop,
            R.string.error_search_transit_stop,
            R.drawable.ic_error_white);
      }
      else if (!hasStops)
      {
        placeholder.setContent(
            R.string.search_transit_stop,
            R.string.search_transit_stop,
            app.organicmaps.sdk.R.drawable.ic_route_planning_train);
      }

      mAdapter.submitList(state.stops);
    });

    queryEditText.requestFocus();
  }

  public static void show(@NonNull androidx.fragment.app.FragmentManager fragmentManager)
  {
    newInstance().show(fragmentManager, TAG);
  }

  private void onStopClicked(@NonNull Match stop)
  {
    SearchEngine.INSTANCE.cancelInteractiveSearch();

    MwmActivity activity = (MwmActivity) requireActivity();

    new ViewModelProvider(activity)
        .get(TransitPlacePageViewModel.class)
        .setSelectedStop(stop);

    activity.showMapObject(createTransitStopMapObject(stop));

    dismiss();
  }

  private void onRouteClicked(@NonNull Match stop)
  {
    MapObject endpoint = createTransitStopMapObject(stop);

    dismiss();

    MwmActivity activity = (MwmActivity) requireActivity();
    activity.startLocationToPoint(endpoint);
  }

  private MapObject createTransitStopMapObject(@NonNull Match stop)
  {
    double lat = stop.getLat().doubleValue();
    double lon = stop.getLon().doubleValue();

    String name = stop.getName();
    if (TextUtils.isEmpty(name))
      name = getString(R.string.search_transit_stop);

    String subtitle = String.format(
        Locale.getDefault(),
        "%s • %.5f, %.5f",
        stop.getType(),
        lat,
        lon
    );

    return MapObject.createMapObject(
        FeatureId.EMPTY,
        MapObject.SEARCH,
        name,
        subtitle,
        lat,
        lon
    );
  }
}
