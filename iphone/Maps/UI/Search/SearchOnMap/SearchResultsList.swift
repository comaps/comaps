import SwiftUI

struct SearchResultsList: View {
  let results: [SearchResult]
  let model: SearchModel

  @Environment(\.accessibilityReduceMotion) private var reduceMotion

  var body: some View {
    let rows = IdentifiedSearchResult.rows(for: results)
    List(rows) { row in
      Button {
        model.select(row.result)
      } label: {
        SearchResultRow(result: row.result)
      }
      .listRowInsets(SearchView.rowInsets)
      .listRowBackground(Color.clear)
    }
    .listStyle(.plain)
    .scrollContentBackground(.hidden)
    .scrollDismissesKeyboard(.immediately)
    .animation(reduceMotion ? nil : .snappy(duration: 0.25), value: rows.map(\.id))
  }
}
