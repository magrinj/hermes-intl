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
  s.exclude_files = "cpp/datetime_icu4c.cpp"
  s.private_header_files = "cpp/hermes_intl_core.h", "cpp/datetime_icu4c.h"
  s.frameworks = "CoreFoundation"
  # The Rust/ICU4X core (scripts/build-prebuilt.sh).
  frameworks = ["prebuilt/ios/HermesIntlCore.xcframework"]
  local_datetime = File.join(__dir__, "prebuilt/ios/HermesIntlDatetime.xcframework")
  datetime_artifacts = ENV["HERMES_INTL_DATETIME_ARTIFACTS"]
  if datetime_artifacts && !datetime_artifacts.empty?
    xcfw = File.expand_path("HermesIntlDatetime.xcframework", datetime_artifacts)
    raise "Missing experimental hermes-intl iOS date-time artifact: #{xcfw}" unless File.exist?(xcfw)
    File.delete(local_datetime) if File.symlink?(local_datetime)
    File.symlink(xcfw, local_datetime) unless File.exist?(local_datetime)
  elsif File.symlink?(local_datetime)
    File.delete(local_datetime)
  end
  if File.exist?(local_datetime)
    frameworks << "prebuilt/ios/HermesIntlDatetime.xcframework"
    s.pod_target_xcconfig = { "GCC_PREPROCESSOR_DEFINITIONS" => "$(inherited) HERMES_INTL_DATETIME_EXPERIMENT=1" }
  end
  s.vendored_frameworks = frameworks

  install_modules_dependencies(s)
end
