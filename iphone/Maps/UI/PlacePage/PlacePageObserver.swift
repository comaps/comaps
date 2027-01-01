final class PlacePageObserver: NSObject, MWMLocationObserver, BookmarksObserver, SelectBookmarkGroupViewControllerDelegate {
  private weak var content: PlacePageContent?

  init(content: PlacePageContent) {
    self.content = content
  }

  func onLocationUpdate(_ location: CLLocation) {
    MainActor.assumeIsolated {
      content?.didUpdateLocation(location)
    }
  }

  func onHeadingUpdate(_ heading: CLHeading) {
    MainActor.assumeIsolated {
      content?.didUpdateHeading(heading)
    }
  }

  func onBookmarksLoadFinished() {
    MainActor.assumeIsolated {
      content?.refresh()
    }
  }

  func onBookmarksCategoryDeleted(_ groupId: MWMMarkGroupID) {
    MainActor.assumeIsolated {
      content?.didDeleteCategory(groupId)
    }
  }

  func bookmarkGroupViewController(_ viewController: SelectBookmarkGroupViewController,
                                   didSelect groupTitle: String,
                                   groupId: MWMMarkGroupID) {
    MainActor.assumeIsolated {
      viewController.dismiss(animated: true)
      content?.didSelectCategory(groupId)
    }
  }
}
