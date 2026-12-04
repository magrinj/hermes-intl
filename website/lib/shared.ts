import { createGetUrl } from 'fumadocs-core/source';

export const appName = 'hermes-intl';
export const tagline = 'Native Intl for React Native.';
export const description =
  'PluralRules, RelativeTimeFormat, ListFormat, Segmenter, DisplayNames, DurationFormat, Locale and NumberFormat for Hermes, backed by ICU4X. A drop-in replacement for the FormatJS polyfills.';
export const basePath = process.env.PAGES_BASE_PATH ?? '';
export const siteUrl = 'https://magrinj.github.io';
export const docsRoute = '/docs';
export const docsImageRoute = '/og/docs';
export const docsContentRoute = '/llms.mdx/docs';

export const gitConfig = {
  user: 'magrinj',
  repo: 'hermes-intl',
  branch: 'main',
  docsDir: 'website/content/docs',
};
export const githubUrl = `https://github.com/${gitConfig.user}/${gitConfig.repo}`;

const getContentUrl = createGetUrl(docsContentRoute);

export function getPageMarkdownUrl(page: { slugs: string[]; locale?: string }) {
  const segments = [...page.slugs, 'content.md'];
  return { segments, url: getContentUrl(segments, page.locale) };
}

const getImageUrl = createGetUrl(docsImageRoute);

export function getPageImageUrl(page: { slugs: string[]; locale?: string }) {
  const segments = [...page.slugs, 'image.png'];
  return { segments, url: getImageUrl(segments, page.locale) };
}
