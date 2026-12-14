export const SITE = {
  url: 'https://blog.jyotiprakash.org',
  title: 'Jyotiprakash Mishra',
  tagline: 'Notes on computing, from first principles',
  description: 'Chapters on computer architecture, operating systems, programming and algorithms, with derivations, measured experiments and interactive quizzes. By Jyotiprakash Mishra.',
  author: 'Jyotiprakash Mishra',
  email: 'mail@jyotiprakash.org',
  links: {
    home: 'https://jyotiprakash.org',
    github: 'https://github.com/ShowMeTheStack',
    linkedin: 'https://www.linkedin.com/in/mishrajp88/',
    scholar: 'https://scholar.google.com/citations?user=sE2dRWIAAAAJ',
    orcid: 'https://orcid.org/0000-0001-7590-1215',
  },
};
/** Stable accent hue per series, used on cards and progress bars. */
export const seriesHue = (slug: string) => {
  const hues = ['#2f5bd3', '#0b8a7a', '#b5621b', '#7a46c7', '#c2386b', '#2b8a3e', '#a07400', '#1f7fb5'];
  let h = 0; for (const ch of slug) h = (h * 31 + ch.charCodeAt(0)) >>> 0;
  return hues[h % hues.length];
};
