import CoreTransferable
import UniformTypeIdentifiers

struct DiagnosticLogFile: Transferable {
  static let fileName = "log.zip"

  static var transferRepresentation: some TransferRepresentation {
    FileRepresentation(exportedContentType: .zip) { _ in
      guard let url = Logger.getLogFileURL() else {
        throw CocoaError(.fileNoSuchFile)
      }
      return SentTransferredFile(url)
    }
    .suggestedFileName(fileName)
  }
}
