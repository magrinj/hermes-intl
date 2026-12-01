const path = require('node:path');
const { withAppBuildGradle, withGradleProperties } = require('expo/config-plugins');

const key = 'hermesIntl.datetimeArtifacts';
const marker = '// hermes-intl experimental date range';

module.exports = function withHermesIntlDateRange(config, { artifactsDir } = {}) {
  if (typeof artifactsDir !== 'string' || !artifactsDir || /[\r\n]/.test(artifactsDir)) {
    throw new Error('hermes-intl/expo requires an artifactsDir path');
  }
  config = withGradleProperties(config, mod => {
    const android = mod.modRequest.platformProjectRoot;
    const dir = path.resolve(mod.modRequest.projectRoot, artifactsDir);
    mod.modResults = mod.modResults.filter(item => item.type !== 'property' || item.key !== key);
    mod.modResults.push({ type: 'property', key, value: path.relative(android, dir) || '.' });
    return mod;
  });
  return withAppBuildGradle(config, mod => {
    if (mod.modResults.language !== 'groovy') {
      throw new Error('hermes-intl/expo currently supports Groovy Android builds only');
    }
    if (!mod.modResults.contents.includes(marker)) {
      mod.modResults.contents += `\n${marker}
android.defaultConfig.externalNativeBuild.cmake.arguments(
    "-DHERMES_INTL_DATETIME_ARTIFACTS=\${rootProject.file(providers.gradleProperty('${key}').get()).absolutePath}"
)
`;
    }
    return mod;
  });
};
