import SwiftUI

struct BugReportView: View {
  let shareSubject: String
  let shareMessage: (String) -> String
  let onContinue: (String, Bool) -> Void
  let onCancel: () -> Void

  @State private var mailAvailability = MailComposer.mailAvailability
  @State private var problemDescription: String = ""
  @State private var includeLogs: Bool = true
  @State private var isCopied: Bool = false
  @FocusState private var isDescriptionFocused: Bool

  private var trimmedDescription: String {
    problemDescription.trimmingCharacters(in: .whitespacesAndNewlines)
  }

  private var usesShareSheet: Bool {
    switch mailAvailability {
    case .appleMail: false
    case .otherMailApp: includeLogs
    case .none: true
    }
  }

  private var footerParagraphs: [String] {
    var paragraphs: [String] = []
    if mailAvailability == .none {
      paragraphs.append(String(format: L("bug_report_no_mail_app"), SocialMedia.emailAddress))
    } else if usesShareSheet {
      paragraphs.append(String(format: L("bug_report_share_explanation"), SocialMedia.emailAddress))
    }
    if includeLogs {
      paragraphs.append(L("bug_report_privacy_logs"))
    }
    paragraphs.append(String(format: L("bug_report_privacy_info"), SocialMedia.emailAddress))
    return paragraphs
  }

  var body: some View {
    NavigationStack {
      Form {
        Section {
          TextField("bug_report_description_prompt", text: $problemDescription, axis: .vertical)
            .lineLimit(4...)
            .focused($isDescriptionFocused)
            .accessibilityLabel("bug_report_description_prompt")
        }

        Section {
          Toggle("bug_report_attach_logs", isOn: $includeLogs)
          if mailAvailability == .none {
            copyButton
          }
        } footer: {
          VStack(alignment: .leading, spacing: 12) {
            ForEach(footerParagraphs, id: \.self) { paragraph in
              Text(paragraph)
            }
          }
        }

        Section {
          NavigationLink {
            FaqView()
          } label: {
            Label("faq", systemImage: "questionmark.circle")
          }
        }
      }
      .navigationTitle("report_a_bug")
      .navigationBarTitleDisplayMode(.inline)
      .toolbar {
        ToolbarItem(placement: .cancellationAction) {
          Button(mailAvailability == .appleMail ? "cancel" : "close", action: onCancel)
        }
        ToolbarItem(placement: .confirmationAction) {
          Group {
            if usesShareSheet {
              shareButton
            } else {
              Button("continue_button") {
                onContinue(trimmedDescription, includeLogs)
              }
            }
          }
          .disabled(trimmedDescription.isEmpty)
        }
      }
      .interactiveDismissDisabled(!trimmedDescription.isEmpty)
      .onAppear {
        isDescriptionFocused = true
      }
      .onChange(of: problemDescription) {
        isCopied = false
      }
      .onReceive(NotificationCenter.default.publisher(for: UIApplication.didBecomeActiveNotification)) { _ in
        mailAvailability = MailComposer.mailAvailability
      }
    }
  }

  @ViewBuilder
  private var shareButton: some View {
    let message = shareMessage(trimmedDescription)
    if includeLogs {
      ShareLink(item: DiagnosticLogFile(),
                subject: Text(verbatim: shareSubject),
                message: Text(verbatim: message),
                preview: SharePreview(Text(verbatim: DiagnosticLogFile.fileName)))
        .labelStyle(.titleOnly)
    } else {
      ShareLink(item: message, subject: Text(verbatim: shareSubject))
        .labelStyle(.titleOnly)
    }
  }

  private var copyButton: some View {
    Button {
      UIPasteboard.general.string = "\(shareSubject)\n\(shareMessage(trimmedDescription))"
      isCopied = true
      AccessibilityNotification.Announcement(L("done")).post()
    } label: {
      Label("copy_to_clipboard", systemImage: isCopied ? "checkmark" : "document.on.clipboard")
    }
    .disabled(trimmedDescription.isEmpty)
  }
}
