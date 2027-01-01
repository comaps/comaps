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

// Get Maven dependencies from the CoMaps Nexus cache
println("========================================")
println("magic nexus happening")
val nexusPassword = System.getenv("NEXUS_PASSWORD")
if (!nexusPassword.isNullOrEmpty()) {
  println("got password applying now")
  val nexusUrl = System.getenv("NEXUS_URL") ?: "https://cdn-fi-1.comaps.app:8443"
  val nexusUser = System.getenv("NEXUS_USER") ?: "ci"
  allprojects {
    println("apply to project")
    afterEvaluate {
    tasks.withType(Test::class.java).configureEach {
      println("apply to task")
      systemProperty("robolectric.dependency.repo.url", "${nexusUrl}/repository/maven-public/")
      systemProperty("robolectric.dependency.repo.id", "nexus")
      systemProperty("robolectric.dependency.repo.username", nexusUser)
      systemProperty("robolectric.dependency.repo.password", nexusPassword)
      systemProperty("robolectric.logging.enabled", "true")
      testLogging {
        exceptionFormat = TestExceptionFormat.FULL
      }
    }
    }
  }
}
