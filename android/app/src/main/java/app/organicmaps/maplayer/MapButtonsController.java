package app.organicmaps.maplayer;

import static app.organicmaps.leftbutton.LeftButtonsHolder.DISABLE_BUTTON_CODE;

import android.animation.ArgbEvaluator;
import android.animation.ObjectAnimator;
import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.drawable.Drawable;
import android.os.Bundle;
import android.util.TypedValue;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;
import android.view.ViewTreeObserver;
import android.widget.LinearLayout;
import android.widget.TextView;
import androidx.annotation.NonNull;
import androidx.annotation.Nullable;
import androidx.annotation.OptIn;
import androidx.core.content.ContextCompat;
import androidx.core.view.ViewCompat;
import androidx.core.view.WindowInsetsCompat;
import androidx.core.widget.NestedScrollView;
import androidx.fragment.app.Fragment;
import androidx.fragment.app.FragmentActivity;
import androidx.lifecycle.Observer;
import androidx.lifecycle.ViewModelProvider;
import app.organicmaps.MwmActivity;
import app.organicmaps.R;
import app.organicmaps.leftbutton.LeftButton;
import app.organicmaps.leftbutton.LeftToggleButton;
import app.organicmaps.sdk.Framework;
import app.organicmaps.sdk.downloader.MapManager;
import app.organicmaps.sdk.downloader.UpdateInfo;
import app.organicmaps.sdk.location.TrackRecorder;
import app.organicmaps.sdk.maplayer.indoor.IndoorManager;
import app.organicmaps.sdk.maplayer.isolines.IsolinesManager;
import app.organicmaps.sdk.maplayer.subway.SubwayManager;
import app.organicmaps.sdk.maplayer.traffic.TrafficManager;
import app.organicmaps.sdk.routing.RoutingController;
import app.organicmaps.sdk.util.Config;
import app.organicmaps.util.ThemeUtils;
import app.organicmaps.util.UiUtils;
import app.organicmaps.util.WindowInsetUtils;
import app.organicmaps.widget.menu.MyPositionButton;
import app.organicmaps.widget.placepage.PlacePageViewModel;
import com.google.android.material.badge.BadgeDrawable;
import com.google.android.material.button.MaterialButton;
import com.google.android.material.badge.BadgeUtils;
import com.google.android.material.badge.ExperimentalBadgeUtils;
import com.google.android.material.floatingactionbutton.FloatingActionButton;
import com.google.android.material.shape.CornerFamily;
import com.google.android.material.shape.RelativeCornerSize;
import com.google.android.material.shape.ShapeAppearanceModel;
import java.util.HashMap;
import java.util.Map;

public class MapButtonsController extends Fragment
{
  Map<MapButtons, View> mButtonsMap;
  private View mFrame;
  private View mInnerLeftButtonsFrame;
  private View mInnerRightButtonsFrame;
  @Nullable
  private View mRoutePreviewButtonsFrame;
  @Nullable
  private View mRoutePreviewPreviousButton;
  @Nullable
  private View mRoutePreviewNextButton;
  @Nullable
  private View mRoutePreviewCancelButton;
  @Nullable
  private TextView mRoutePreviewPosition;
  @Nullable
  private View mBottomButtonsFrame;
  @Nullable
  private LayersButton mToggleMapLayerButton;
  @Nullable
  FloatingActionButton mTrackRecordingStatusButton;
  @Nullable
  private NestedScrollView mIndoorLevelsScroll;
  @Nullable
  private LinearLayout mIndoorLevelsContainer;
  private boolean mHasIndoorLevels = false;

  @Nullable
  private MyPositionButton mNavMyPosition;
  private SearchWheel mSearchWheel;
  private BadgeDrawable mBadgeDrawable;
  private float mContentHeight;
  private float mContentWidth;

  private MapButtonClickListener mMapButtonClickListener;
  private PlacePageViewModel mPlacePageViewModel;
  private MapButtonsViewModel mMapButtonsViewModel;

  private final Observer<Integer> mPlacePageDistanceToTopObserver = this::move;
  private final Observer<Boolean> mButtonHiddenObserver = this::setButtonsHidden;
  private final Observer<Integer> mMyPositionModeObserver = this::updateNavMyPositionButton;
  private final Observer<SearchWheel.SearchOption> mSearchOptionObserver = this::onSearchOptionChange;
  private final Observer<Boolean> mTrackRecorderObserver = (enable) ->
  {
    updateMenuBadge(enable);
    showButton(enable, MapButtons.trackRecordingStatus);
    updateLeftButtonToggleState(enable);
  };
  private final Observer<Integer> mTopButtonMarginObserver = this::updateTopButtonsMargin;
  private final Observer<MapButtonsViewModel.RoutePreviewControlsState> mRoutePreviewControlsObserver =
      this::updateRoutePreviewControls;

  private LeftButton mLeftButton;

  @Nullable
  @Override
  public View onCreateView(@NonNull LayoutInflater inflater, @Nullable ViewGroup container,
                           @Nullable Bundle savedInstanceState)
  {
    final FragmentActivity activity = requireActivity();
    mMapButtonClickListener = (MwmActivity) activity;
    mPlacePageViewModel = new ViewModelProvider(activity).get(PlacePageViewModel.class);
    mMapButtonsViewModel = new ViewModelProvider(activity).get(MapButtonsViewModel.class);
    final LayoutMode layoutMode = mMapButtonsViewModel.getLayoutMode().getValue();
    if (layoutMode == LayoutMode.navigation)
      mFrame = inflater.inflate(R.layout.map_buttons_layout_navigation, container, false);
    else if (layoutMode == LayoutMode.planning)
      mFrame = inflater.inflate(R.layout.map_buttons_layout_planning, container, false);
    else
      mFrame = inflater.inflate(R.layout.map_buttons_layout_regular, container, false);

    mInnerLeftButtonsFrame = mFrame.findViewById(R.id.map_buttons_inner_left);
    mInnerRightButtonsFrame = mFrame.findViewById(R.id.map_buttons_inner_right);
    mBottomButtonsFrame = mFrame.findViewById(R.id.map_buttons_bottom);
    mRoutePreviewButtonsFrame = mFrame.findViewById(R.id.route_preview_buttons_container);
    mRoutePreviewCancelButton = mFrame.findViewById(R.id.nav_route_preview_cancel);
    mRoutePreviewPreviousButton = mFrame.findViewById(R.id.nav_route_preview_prev);
    mRoutePreviewNextButton = mFrame.findViewById(R.id.nav_route_preview_next);
    mRoutePreviewPosition = mFrame.findViewById(R.id.nav_route_preview_text);

    if (mRoutePreviewCancelButton != null)
      mRoutePreviewCancelButton.setOnClickListener(
          v -> mMapButtonClickListener.onMapButtonClick(MapButtons.routePreviewCancel));
    if (mRoutePreviewPreviousButton != null)
      mRoutePreviewPreviousButton.setOnClickListener(
          v -> mMapButtonClickListener.onMapButtonClick(MapButtons.routePreviewPrevious));
    if (mRoutePreviewNextButton != null)
      mRoutePreviewNextButton.setOnClickListener(
          v -> mMapButtonClickListener.onMapButtonClick(MapButtons.routePreviewNext));

    mButtonsMap = new HashMap<>();

    initBottomButtons();

    final View zoomFrame = mFrame.findViewById(R.id.zoom_buttons_container);
    mFrame.findViewById(R.id.nav_zoom_in)
        .setOnClickListener((v) -> mMapButtonClickListener.onMapButtonClick(MapButtons.zoomIn));
    mFrame.findViewById(R.id.nav_zoom_out)
        .setOnClickListener((v) -> mMapButtonClickListener.onMapButtonClick(MapButtons.zoomOut));
    final View myPosition = mFrame.findViewById(R.id.my_position);
    mNavMyPosition =
        new MyPositionButton(myPosition, (v) -> mMapButtonClickListener.onMapButtonClick(MapButtons.myPosition));

    // Some buttons do not exist in navigation mode
    mToggleMapLayerButton = mFrame.findViewById(R.id.layers_button);
    if (mToggleMapLayerButton != null)
    {
      mToggleMapLayerButton.setOnClickListener(
          view -> mMapButtonClickListener.onMapButtonClick(MapButtons.toggleMapLayer));
      mToggleMapLayerButton.setVisibility(View.VISIBLE);
    }
    mMapButtonsViewModel.setTopButtonsMarginTop(-1);
    mIndoorLevelsScroll = mFrame.findViewById(R.id.indoor_levels_scroll);
    mIndoorLevelsContainer = mFrame.findViewById(R.id.indoor_levels_container);
    if (mIndoorLevelsScroll != null && mIndoorLevelsScroll.getBackground() != null)
      mIndoorLevelsScroll.getBackground().setAlpha(51); // 20% opacity
    mTrackRecordingStatusButton = mFrame.findViewById(R.id.track_recording_status);
    if (mTrackRecordingStatusButton != null)
      mTrackRecordingStatusButton.setOnClickListener(
          view -> mMapButtonClickListener.onMapButtonClick(MapButtons.trackRecordingStatus));

    mSearchWheel = new SearchWheel(mFrame,
                                   (v)
                                       -> mMapButtonClickListener.onMapButtonClick(MapButtons.search),
                                   (v) -> mMapButtonClickListener.onSearchCanceled(), mMapButtonsViewModel);

    // Get the maximum height the buttons can occupy
    mFrame.addOnLayoutChangeListener(new MapButtonsController.ContentViewLayoutChangeListener(mFrame));
    // Re-snap the indoor level picker's height on rotation/resize
    mFrame.addOnLayoutChangeListener((v, left, top, right, bottom, oldLeft, oldTop, oldRight, oldBottom) ->
    {
      if (mHasIndoorLevels && mIndoorLevelsContainer != null
          && (bottom - top != oldBottom - oldTop || right - left != oldRight - oldLeft))
        fitIndoorLevels(mIndoorLevelsContainer.getChildCount(), -1);
    });

    mButtonsMap.put(MapButtons.zoom, zoomFrame);
    mButtonsMap.put(MapButtons.myPosition, myPosition);
    if (mIndoorLevelsScroll != null)
      mButtonsMap.put(MapButtons.indoorLevels, mIndoorLevelsScroll);

    if (mToggleMapLayerButton != null)
      mButtonsMap.put(MapButtons.toggleMapLayer, mToggleMapLayerButton);
    if (mTrackRecordingStatusButton != null)
      mButtonsMap.put(MapButtons.trackRecordingStatus, mTrackRecordingStatusButton);
    showButton(false, MapButtons.trackRecordingStatus);

    if (mIndoorLevelsScroll != null)
      updateIndoorLevels(IndoorManager.getViewportLevels(), IndoorManager.getActiveLevel());

    return mFrame;
  }

  private void initBottomButtons()
  {
    // universal button
    applyLeftButton();

    // bookmarks button
    View bookmarksButton = mFrame.findViewById(R.id.btn_bookmarks);
    if (bookmarksButton != null)
    {
      bookmarksButton.setOnClickListener((v) -> mMapButtonClickListener.onMapButtonClick(MapButtons.bookmarks));
      mButtonsMap.put(MapButtons.bookmarks, bookmarksButton);
    }

    // search button
    View searchButton = mFrame.findViewById(R.id.btn_search);
    if (searchButton != null)
    {
      searchButton.setOnClickListener((v) -> mMapButtonClickListener.onMapButtonClick(MapButtons.bookmarks));
      mButtonsMap.put(MapButtons.search, searchButton);
    }

    // menu button
    View menuButton = mFrame.findViewById(R.id.menu_button);
    if (menuButton != null)
    {
      menuButton.setOnClickListener((v) -> mMapButtonClickListener.onMapButtonClick(MapButtons.menu));
      // This hack is needed to show the badge on the initial startup. For some reason, updateMenuBadge does not work
      // from onResume() there.
      menuButton.getViewTreeObserver().addOnGlobalLayoutListener(new ViewTreeObserver.OnGlobalLayoutListener() {
        @Override
        public void onGlobalLayout()
        {
          updateMenuBadge();
          menuButton.getViewTreeObserver().removeOnGlobalLayoutListener(this);
        }
      });
      mButtonsMap.put(MapButtons.menu, menuButton);
    }
  }

  private void applyLeftButton()
  {
    FloatingActionButton leftButtonView = mFrame.findViewById(R.id.left_button);
    if (leftButtonView != null && mLeftButton != null && !mLeftButton.getCode().equals(DISABLE_BUTTON_CODE))
    {
      UiUtils.show(leftButtonView);

      Context context = getContext();
      if (context == null)
        return;

      leftButtonView.setImageTintList(ColorStateList.valueOf(ThemeUtils.getColor(context, R.attr.iconTint)));

      mLeftButton.drawIcon(leftButtonView);
      leftButtonView.setContentDescription(mLeftButton.getPrefsName());
      leftButtonView.setOnClickListener((v) -> mLeftButton.onClick(leftButtonView));
      //      else
      //      {
      //        helpButton.setImageResource(R.drawable.ic_launcher);
      //      }
      //      // Keep this button colorful in normal theme.
      //      if (!ThemeUtils.isNightTheme())
      //        helpButton.getDrawable().setTintList(null);
    }
    else if (leftButtonView != null)
    {
      UiUtils.hide(leftButtonView);
    }
  }

  public void showButton(boolean show, MapButtonsController.MapButtons button)
  {
    // TODO(AB): Why do we need this check? Isn't it better to crash and fix the wrong logic ASAP?
    final View buttonView = mButtonsMap.get(button);
    if (buttonView == null)
      return;
    switch (button)
    {
    case zoom: UiUtils.showIf(show && Config.showZoomButtons(), buttonView); break;
    case indoorLevels: UiUtils.showIf(show && mHasIndoorLevels, buttonView); break;
    case toggleMapLayer:
      if (mToggleMapLayerButton != null)
        UiUtils.showIf(show && !isInNavigationMode(), mToggleMapLayerButton);
      break;
    case myPosition:
      if (mNavMyPosition != null)
        mNavMyPosition.showButton(show);
      break;
    case search: mSearchWheel.show(show);
    case bookmarks:
    case menu: UiUtils.showIf(show, buttonView); break;
    case trackRecordingStatus:
      UiUtils.showIf(show, buttonView);
      animateIconBlinking(show, (FloatingActionButton) buttonView);
    }
  }

  void animateIconBlinking(boolean show, @NonNull FloatingActionButton button)
  {
    if (show)
    {
      Drawable drawable = button.getDrawable();
      ObjectAnimator colorAnimator = ObjectAnimator.ofArgb(drawable, "tint", 0xFF757575, 0xFFFF0000);
      colorAnimator.setDuration(2500);
      colorAnimator.setEvaluator(new ArgbEvaluator());
      colorAnimator.setRepeatCount(ObjectAnimator.INFINITE);
      colorAnimator.setRepeatMode(ObjectAnimator.REVERSE);
      colorAnimator.start();
    }
  }

  private static int dpToPx(float dp, Context context)
  {
    return (int) TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, dp, context.getResources().getDisplayMetrics());
  }

  private void updateTopButtonsMargin(int margin)
  {
    if (margin == -1 || mTrackRecordingStatusButton == null)
      return;
    ViewGroup.MarginLayoutParams params = (ViewGroup.MarginLayoutParams) mTrackRecordingStatusButton.getLayoutParams();
    params.topMargin = margin;
    mTrackRecordingStatusButton.setLayoutParams(params);
  }

  @OptIn(markerClass = ExperimentalBadgeUtils.class)
  private void updateMenuBadge(Boolean enable)
  {
    final View menuButton = mButtonsMap.get(MapButtons.menu);
    final Context context = getContext();
    // Sometimes the global layout listener fires when the fragment is not attached to a context
    if (menuButton == null || context == null)
      return;
    final UpdateInfo info = MapManager.nativeGetUpdateInfo(null);
    final int count = (info == null ? 0 : info.filesCount);
    final int verticalOffset = dpToPx(8, context) + dpToPx(Integer.toString(0).length() * 5, context);

    if (count == 0)
    {
      BadgeUtils.detachBadgeDrawable(mBadgeDrawable, menuButton);
      mBadgeDrawable = BadgeDrawable.create(context);
      mBadgeDrawable.setMaxCharacterCount(0);
      mBadgeDrawable.setHorizontalOffset(verticalOffset);
      mBadgeDrawable.setVerticalOffset(dpToPx(9, context));
      mBadgeDrawable.setBackgroundColor(ContextCompat.getColor(context, R.color.active_track_recording));
      mBadgeDrawable.setVisible(enable);
      BadgeUtils.attachBadgeDrawable(mBadgeDrawable, menuButton);
    }
  }

  @OptIn(markerClass = com.google.android.material.badge.ExperimentalBadgeUtils.class)
  public void updateMenuBadge()
  {
    final View menuButton = mButtonsMap.get(MapButtons.menu);
    final Context context = getContext();
    // Sometimes the global layout listener fires when the fragment is not attached to a context
    if (menuButton == null || context == null)
      return;
    final UpdateInfo info = MapManager.nativeGetUpdateInfo(null);
    final int count = (info == null ? 0 : info.filesCount);
    final int verticalOffset = dpToPx(8, context) + dpToPx(Integer.toString(0).length() * 5, context);
    BadgeUtils.detachBadgeDrawable(mBadgeDrawable, menuButton);
    mBadgeDrawable = BadgeDrawable.create(context);
    mBadgeDrawable.setMaxCharacterCount(3);
    mBadgeDrawable.setHorizontalOffset(verticalOffset);
    mBadgeDrawable.setVerticalOffset(dpToPx(9, context));
    mBadgeDrawable.setNumber(count);
    mBadgeDrawable.setVisible(count > 0);
    BadgeUtils.attachBadgeDrawable(mBadgeDrawable, menuButton);

    updateMenuBadge(TrackRecorder.nativeIsTrackRecordingEnabled());
  }

  public void updateIndoorLevels(@NonNull double[] levels, double activeLevel)
  {
    // Don't update levels if we're in the middle of exiting this view
    if (!isAdded() || mIndoorLevelsScroll == null || mIndoorLevelsContainer == null)
      return;

    mIndoorLevelsContainer.removeAllViews();
    mHasIndoorLevels = levels.length > 0;
    final boolean outdoors = IndoorManager.isOutdoors();

    for (int i = 0; i < levels.length; i++)
    {
      final double level = levels[i];
      final MaterialButton button = createIndoorLevelButton(level, i, levels.length, !outdoors && level == activeLevel);
      button.setOnClickListener(v -> IndoorManager.toggleLevel(level));
      mIndoorLevelsContainer.addView(button);
    }

    if (mHasIndoorLevels)
    {
      int activeIndex = 0;
      for (int i = 0; i < levels.length; i++)
        if (levels[i] == activeLevel)
          activeIndex = i;
      fitIndoorLevels(levels.length, activeIndex);
    }

    // Hide the level picker along with the zoom buttons
    updateButtonsVisibility();
  }

  private void fitIndoorLevels(int levelCount, int activeIndex)
  {
    if (mIndoorLevelsScroll == null)
      return;

    mIndoorLevelsScroll.post(() ->
    {
      if (!isAdded() || mIndoorLevelsScroll == null)
        return;

      final int viewportHeight = snapIndoorLevelsHeight(levelCount);
      if (activeIndex < 0)
        return;

      mIndoorLevelsScroll.post(() ->
      {
        if (isAdded())
          centerActiveLevel(activeIndex, levelCount, viewportHeight);
      });
    });
  }

  private int snapIndoorLevelsHeight(int levelCount)
  {
    if (mIndoorLevelsScroll == null)
      return 0;

    final int buttonSize = getResources().getDimensionPixelSize(R.dimen.map_button_size);
    final int gap = getResources().getDimensionPixelSize(R.dimen.margin_eighth_plus);
    final int padding = mIndoorLevelsScroll.getPaddingTop() + mIndoorLevelsScroll.getPaddingBottom();
    final int contentHeight = levelCount * buttonSize + (levelCount - 1) * gap + padding;

    int availableHeight = contentHeight;
    final View zoomFrame = mButtonsMap == null ? null : mButtonsMap.get(MapButtons.zoom);
    final ViewGroup.LayoutParams params = mIndoorLevelsScroll.getLayoutParams();
    if (zoomFrame != null && zoomFrame.getTop() > 0)
    {
      int marginTop = 0;
      int marginBottom = 0;
      if (params instanceof ViewGroup.MarginLayoutParams)
      {
        marginTop = ((ViewGroup.MarginLayoutParams) params).topMargin;
        marginBottom = ((ViewGroup.MarginLayoutParams) params).bottomMargin;
      }
      availableHeight = zoomFrame.getTop() - marginTop - marginBottom;
    }

    final int perButton = buttonSize + gap;
    final int buttonsThatFit = Math.max(1, (availableHeight - padding + gap) / perButton);
    final int shownButtons = Math.min(levelCount, buttonsThatFit);
    final int snappedHeight = shownButtons * buttonSize + (shownButtons - 1) * gap + padding;

    params.height = Math.min(snappedHeight, contentHeight);
    mIndoorLevelsScroll.setLayoutParams(params);
    return params.height;
  }

  private void centerActiveLevel(int index, int levelCount, int viewportHeight)
  {
    if (mIndoorLevelsScroll == null || index < 0 || viewportHeight <= 0)
      return;

    final int buttonSize = getResources().getDimensionPixelSize(R.dimen.map_button_size);
    final int gap = getResources().getDimensionPixelSize(R.dimen.margin_eighth_plus);
    final int paddingTop = mIndoorLevelsScroll.getPaddingTop();
    final int contentHeight =
        levelCount * buttonSize + (levelCount - 1) * gap + paddingTop + mIndoorLevelsScroll.getPaddingBottom();

    final int buttonTop = paddingTop + index * (buttonSize + gap);
    final int target = buttonTop - (viewportHeight - buttonSize) / 2;
    final int maxScroll = Math.max(0, contentHeight - viewportHeight);
    mIndoorLevelsScroll.scrollTo(0, Math.min(Math.max(0, target), maxScroll));
  }

  @NonNull
  private MaterialButton createIndoorLevelButton(double level, int index, int count, boolean active)
  {
    final Context context = requireContext();
    final MaterialButton button = (MaterialButton) LayoutInflater.from(context)
                                      .inflate(R.layout.map_button_indoor_level, mIndoorLevelsContainer, false);
    button.setText(IndoorManager.formatLevel(level));

    // Highlight the currently selected floor
    if (active)
    {
      button.setBackgroundTintList(
          ColorStateList.valueOf(ThemeUtils.getColor(context, com.google.android.material.R.attr.colorPrimary)));
      button.setTextColor(ThemeUtils.getColor(context, com.google.android.material.R.attr.colorOnPrimary));
    }

    // Round the top and bottom of the level selector, with the middle buttons rounded squares
    final RelativeCornerSize round = new RelativeCornerSize(0.5f);
    final RelativeCornerSize square = new RelativeCornerSize(0.12f);
    final boolean isTop = index == 0;
    final boolean isBottom = index == count - 1;
    button.setShapeAppearanceModel(ShapeAppearanceModel.builder()
                                       .setTopLeftCorner(CornerFamily.ROUNDED, isTop ? round : square)
                                       .setTopRightCorner(CornerFamily.ROUNDED, isTop ? round : square)
                                       .setBottomLeftCorner(CornerFamily.ROUNDED, isBottom ? round : square)
                                       .setBottomRightCorner(CornerFamily.ROUNDED, isBottom ? round : square)
                                       .build());

    if (!isBottom)
    {
      final LinearLayout.LayoutParams lp = (LinearLayout.LayoutParams) button.getLayoutParams();
      lp.bottomMargin = getResources().getDimensionPixelSize(R.dimen.margin_eighth_plus);
    }

    return button;
  }

  public void updateLayerButton()
  {
    if (mToggleMapLayerButton == null)
      return;
    final boolean buttonSelected = TrafficManager.INSTANCE.isEnabled() || IsolinesManager.isEnabled()
                                || SubwayManager.isEnabled() || Framework.nativeIsOutdoorsLayerEnabled();
    mToggleMapLayerButton.setHasActiveLayers(buttonSelected);
  }

  private boolean isBehindPlacePage(View v)
  {
    if (mPlacePageViewModel == null)
      return false;
    final Integer placePageWidth = mPlacePageViewModel.getPlacePageWidth().getValue();
    if (placePageWidth != null)
      return !(mContentWidth / 2 > (placePageWidth.floatValue() / 2.0) + v.getWidth());
    return true;
  }

  private boolean isMoving(View v)
  {
    return v.getTranslationY() < 0;
  }

  public void move(float translationY)
  {
    if (mContentHeight == 0)
      return;

    // Move the buttons containers to follow the place page
    if (mInnerRightButtonsFrame != null
        && (isBehindPlacePage(mInnerRightButtonsFrame) || isMoving(mInnerRightButtonsFrame)))
      applyMove(mInnerRightButtonsFrame, translationY);
    if (mInnerLeftButtonsFrame != null
        && (isBehindPlacePage(mInnerLeftButtonsFrame) || isMoving(mInnerLeftButtonsFrame)))
      applyMove(mInnerLeftButtonsFrame, translationY);
  }

  private void applyMove(View frame, float translationY)
  {
    final float rightTranslation = translationY - frame.getBottom();
    final float appliedTranslation = rightTranslation <= 0 ? rightTranslation : 0;
    frame.setTranslationY(appliedTranslation);
    updateButtonsVisibility(appliedTranslation, frame);
  }

  public void updateButtonsVisibility()
  {
    if (mInnerLeftButtonsFrame != null)
      updateButtonsVisibility(mInnerLeftButtonsFrame.getTranslationY(), mInnerLeftButtonsFrame);
    if (mInnerRightButtonsFrame != null)
      updateButtonsVisibility(mInnerRightButtonsFrame.getTranslationY(), mInnerRightButtonsFrame);
  }

  private void updateButtonsVisibility(final float translation, @Nullable View parent)
  {
    if (parent == null)
      return;
    for (Map.Entry<MapButtons, View> entry : mButtonsMap.entrySet())
    {
      final View button = entry.getValue();
      if (button.getParent() == parent)
      {
        int toleranceOffset = switch (entry.getKey())
        {
          // Offset tolerance for the zoom buttons and indoor level picker
          case zoomIn, zoomOut, zoom, indoorLevels -> -140;
          default -> 0;
        };
        int offset = entry.getKey() == MapButtons.indoorLevels
            ? (int) (translation + button.getBottom())
            : getViewTopOffset(translation, button);
        showButton(offset >= toleranceOffset, entry.getKey());
      }
    }
  }

  private float getBottomButtonsHeight()
  {
    if (mBottomButtonsFrame != null && mFrame != null && UiUtils.isVisible(mFrame))
      return mBottomButtonsFrame.getMeasuredHeight();
    else
      return 0;
  }

  public void setButtonsHidden(boolean buttonHidden)
  {
    UiUtils.showIf(!buttonHidden, mFrame);
    if (!buttonHidden)
      updateButtonsVisibility();
    mMapButtonsViewModel.setBottomButtonsHeight(getBottomButtonsHeight());
  }

  private boolean isInNavigationMode()
  {
    return RoutingController.get().isPlanning() || RoutingController.get().isNavigating();
  }

  public void updateNavMyPositionButton(int newMode)
  {
    if (mNavMyPosition != null)
      mNavMyPosition.update(newMode);
  }

  private int getViewTopOffset(float translation, View v)
  {
    return (int) (translation + v.getTop());
  }

  @Override
  public void onDestroyView()
  {
    mIndoorLevelsScroll = null;
    mIndoorLevelsContainer = null;
    super.onDestroyView();
  }

  @Override
  public void onStart()
  {
    super.onStart();
    final FragmentActivity activity = requireActivity();
    mPlacePageViewModel.getPlacePageDistanceToTop().observe(activity, mPlacePageDistanceToTopObserver);
    mMapButtonsViewModel.getButtonsHidden().observe(activity, mButtonHiddenObserver);
    mMapButtonsViewModel.getMyPositionMode().observe(activity, mMyPositionModeObserver);
    mMapButtonsViewModel.getSearchOption().observe(activity, mSearchOptionObserver);
    mMapButtonsViewModel.getTrackRecorderState().observe(activity, mTrackRecorderObserver);
    mMapButtonsViewModel.getTopButtonsMarginTop().observe(activity, mTopButtonMarginObserver);
    mMapButtonsViewModel.getRoutePreviewControlsState().observe(activity, mRoutePreviewControlsObserver);
  }

  public void onResume()
  {
    super.onResume();
    mSearchWheel.onResume();
    updateMenuBadge();
    updateLayerButton();
    final WindowInsetUtils.PaddingInsetsListener insetsListener =
        new WindowInsetUtils.PaddingInsetsListener.Builder()
            .setInsetsTypeMask(WindowInsetsCompat.Type.systemBars() | WindowInsetsCompat.Type.displayCutout())
            .setAllSides()
            .build();
    ViewCompat.setOnApplyWindowInsetsListener(mFrame, insetsListener);
    // Fixes insets on older Androids and with a search opened via API on all Androids.
    if (mFrame.hasWindowFocus())
      ViewCompat.requestApplyInsets(mFrame);
  }

  @Override
  public void onPause()
  {
    ViewCompat.setOnApplyWindowInsetsListener(mFrame, null);
    super.onPause();
  }

  @Override
  public void onStop()
  {
    super.onStop();
    mMapButtonsViewModel.getTopButtonsMarginTop().removeObserver(mTopButtonMarginObserver);
    mPlacePageViewModel.getPlacePageDistanceToTop().removeObserver(mPlacePageDistanceToTopObserver);
    mMapButtonsViewModel.getButtonsHidden().removeObserver(mButtonHiddenObserver);
    mMapButtonsViewModel.getMyPositionMode().removeObserver(mMyPositionModeObserver);
    mMapButtonsViewModel.getSearchOption().removeObserver(mSearchOptionObserver);
    mMapButtonsViewModel.getRoutePreviewControlsState().removeObserver(mRoutePreviewControlsObserver);
  }

  private void updateRoutePreviewControls(@Nullable MapButtonsViewModel.RoutePreviewControlsState state)
  {
    if (mRoutePreviewButtonsFrame == null)
      return;

    if (state == null || !state.isVisible())
    {
      UiUtils.hide(mRoutePreviewButtonsFrame);
      return;
    }

    UiUtils.show(mRoutePreviewButtonsFrame);
    if (mRoutePreviewPosition != null)
      mRoutePreviewPosition.setText(state.positionText());
    if (mRoutePreviewPreviousButton != null)
      mRoutePreviewPreviousButton.setEnabled(state.allowPrevious());
    if (mRoutePreviewNextButton != null)
      mRoutePreviewNextButton.setEnabled(state.allowNext());
  }

  public void onSearchOptionChange(@Nullable SearchWheel.SearchOption searchOption)
  {
    if (searchOption == null)
      mSearchWheel.reset();
  }

  public void setLeftButton(LeftButton leftButton)
  {
    this.mLeftButton = leftButton;
  }

  public void reloadLeftButton(LeftButton leftButton)
  {
    setLeftButton(leftButton);
    applyLeftButton();
  }

  private void updateLeftButtonToggleState(boolean isEnabled)
  {
    if (mLeftButton instanceof LeftToggleButton)
    {
      ((LeftToggleButton) mLeftButton).setChecked(isEnabled);

      reloadLeftButton(mLeftButton);
    }
  }

  public enum LayoutMode
  {
    regular,
    planning,
    navigation
  }

  public enum MapButtons
  {
    myPosition,
    toggleMapLayer,
    zoomIn,
    zoomOut,
    zoom,
    indoorLevels,
    search,
    bookmarks,
    menu,
    help,
    trackRecordingStatus,
    routePreviewPrevious,
    routePreviewNext,
    routePreviewCancel
  }

  public interface MapButtonClickListener
  {
    void onMapButtonClick(MapButtons button);

    void onSearchCanceled();
  }

  private class ContentViewLayoutChangeListener implements View.OnLayoutChangeListener
  {
    @NonNull
    private final View mContentView;

    public ContentViewLayoutChangeListener(@NonNull View contentView)
    {
      mContentView = contentView;
    }

    @Override
    public void onLayoutChange(View v, int left, int top, int right, int bottom, int oldLeft, int oldTop, int oldRight,
                               int oldBottom)
    {
      mContentHeight = bottom - top;
      mContentWidth = right - left;
      mMapButtonsViewModel.setBottomButtonsHeight(getBottomButtonsHeight());
      mContentView.removeOnLayoutChangeListener(this);
    }
  }
}
