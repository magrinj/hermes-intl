require "json"

package = JSON.parse(File.read(File.join(__dir__, "package.json")))

Pod::Spec.new do |s|
  s.name         = "HermesIntl"
  s.version      = package["version"]
  s.summary      = package["description"]
  s.homepage     = "https://github.com/magrinj/hermes-intl"
  s.license      = package["license"]
  s.authors      = package["author"]
  s.platforms    = { :ios => "15.1" }
  s.source       = { :git => "https://github.com/magrinj/hermes-intl.git", :tag => "v#{s.version}" }

  s.source_files = "cpp/*.{h,cpp}", "ios/*.{h,mm}"
  s.private_header_files = "cpp/hermes_intl_core.h"
  s.frameworks = "CoreFoundation"
  # The Rust/ICU4X core (scripts/build-prebuilt.sh).
  frameworks = ["prebuilt/ios/HermesIntlCore.xcframework"]
  local_datetime = File.join(__dir__, "prebuilt/ios/HermesIntlDatetime.xcframework")
  datetime_artifacts = ENV["HERMES_INTL_DATETIME_ARTIFACTS"]
  if File.exist?(local_datetime)
    frameworks << "prebuilt/ios/HermesIntlDatetime.xcframework"
    s.pod_target_xcconfig = { "GCC_PREPROCESSOR_DEFINITIONS" => "$(inherited) HERMES_INTL_DATETIME_EXPERIMENT=1" }
  elsif datetime_artifacts && !datetime_artifacts.empty?
    xcfw = File.expand_path("HermesIntlDatetime.xcframework", datetime_artifacts)
    raise "Missing experimental hermes-intl iOS date-time artifact: #{xcfw}" unless File.exist?(xcfw)
    sim_slice = File.join(xcfw, "ios-arm64-simulator")
    dev_slice = File.join(xcfw, "ios-arm64")
    xcconfig = { "GCC_PREPROCESSOR_DEFINITIONS" => "$(inherited) HERMES_INTL_DATETIME_EXPERIMENT=1" }
    xcconfig["FRAMEWORK_SEARCH_PATHS[sdk=iphonesimulator*]"] = "$(inherited) \"#{sim_slice}\"" if File.exist?(sim_slice)
    xcconfig["FRAMEWORK_SEARCH_PATHS[sdk=iphoneos*]"] = "$(inherited) \"#{dev_slice}\"" if File.exist?(dev_slice)
    xcconfig["OTHER_LDFLAGS"] = "$(inherited) -framework HermesIntlDatetime"
    s.pod_target_xcconfig = xcconfig
    s.user_target_xcconfig = {
      "FRAMEWORK_SEARCH_PATHS[sdk=iphonesimulator*]" => File.exist?(sim_slice) ? "$(inherited) \"#{sim_slice}\"" : "$(inherited)",
      "FRAMEWORK_SEARCH_PATHS[sdk=iphoneos*]" => File.exist?(dev_slice) ? "$(inherited) \"#{dev_slice}\"" : "$(inherited)",
    }
  end
  s.vendored_frameworks = frameworks

  install_modules_dependencies(s)
end
