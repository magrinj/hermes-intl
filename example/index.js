import './src/setup-hermes-intl';
import { AppRegistry } from 'react-native';
import { experimentalFormatDateRangeUtc } from 'hermes-intl';
import App from './src/App';
import { name as appName } from './app.json';

// A logcat smoke test for opt-in native date range builds.
for (const locale of ['en-US', 'de', 'ja', 'th', 'zh-Hant-HK']) {
  const result = experimentalFormatDateRangeUtc(locale, Date.UTC(2026, 10, 2), Date.UTC(2026, 10, 7));
  if (result !== undefined) {
    console.log('HERMES_INTL_DATE_RANGE ' + JSON.stringify({ locale, result }));
  }
}

AppRegistry.registerComponent(appName, () => App);
