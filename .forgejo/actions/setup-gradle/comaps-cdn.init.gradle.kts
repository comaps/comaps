import org.gradle.api.tasks.testing.logging.TestExceptionFormat

// Maven Central rate limits our runners on large downloads, so CI fetches these from the CoMaps CDN.
// Pinned to versions uploaded to the CDN, other versions keep coming from the regular repositories.
beforeSettings(closureOf<Settings> {
  dependencyResolutionManagement.repositories {
    exclusiveContent {
      forRepository {
        ivy {
          name = "CoMapsCdn"
          url = uri("https://cdn-us-1.comaps.app/dependencies")
          patternLayout {
            artifact("[artifact]-[revision].[ext]")
          }
          metadataSources {
            artifact()
          }
        }
      }
      filter {
        includeVersion("org.robolectric", "nativeruntime-dist-compat", "1.0.18")
      }
    }
  }
})

// Anyone can read the CoMaps cache, only logged-in jobs make it download new files
val cacheUrl = System.getenv("NEXUS_URL") ?: "https://cdn-fi-1.comaps.app:8443"
val cacheUser = System.getenv("NEXUS_USER") ?: "ci"
val cachePassword = System.getenv("NEXUS_PASSWORD")
allprojects {
  afterEvaluate {
    tasks.withType(Test::class.java).configureEach {
      systemProperty("robolectric.dependency.repo.url", "${cacheUrl}/maven-central/")
      systemProperty("robolectric.dependency.repo.id", "comaps")
      if (!cachePassword.isNullOrEmpty()) {
        systemProperty("robolectric.dependency.repo.username", cacheUser)
        systemProperty("robolectric.dependency.repo.password", cachePassword)
      }
      testLogging {
        exceptionFormat = TestExceptionFormat.FULL
      }
    }
  }
}
