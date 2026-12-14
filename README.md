# blog.jyotiprakash.org

Source of [blog.jyotiprakash.org](https://blog.jyotiprakash.org), the teaching blog of Jyotiprakash Mishra:
chapter-length series on C programming, operating systems, and computer organization and architecture, with
worked derivations, diagrams, runnable programs and interactive quizzes.

The site is fully static, built with [Astro](https://astro.build) and published on GitHub Pages. It has no
server, no tracking and no accounts; quiz and reading progress stay in the reader's browser.

## Building

```sh
npm ci
npm run build      # output in dist/
npm run dev        # local preview on 127.0.0.1
```

Chapters live in `content/revamp/<slug>/` (`index.md`, `quiz.json`, `figures/`); series order and redirects for old
URLs are in `content/chapter_map.json`. Pushing to `main` builds and deploys the site.

## Copyright

Copyright © 2026 Jyotiprakash Mishra (mail@jyotiprakash.org). All chapter text, figures and quizzes are by
Jyotiprakash Mishra and are licensed under CC BY-NC-SA 4.0; code samples and site code are licensed under MIT.
Reuse requires attribution to Jyotiprakash Mishra with a link to https://blog.jyotiprakash.org. See `LICENSE`.
