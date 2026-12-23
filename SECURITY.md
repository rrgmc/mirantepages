# Security policy

## Report a vulnerability

Please do not open a public issue for a vulnerability. Report it in one of these ways:

- **On GitHub:** open the [Security page](https://github.com/rrgmc/mirantepages/security) of this repository and choose **Report a vulnerability**. Only you and the maintainer can read the report.
- **By email:** write to Rangel Reale (realerangel@gmail.com), with "Mirante Pages security" in the subject.

Say what someone could do with it, how to reproduce it, and which version and system you used. Leave out real passwords, cookies and private addresses.

Mirante Pages is maintained by one person, so an answer can take some days. Please wait for a release with the fix before you publish the details.

## Versions that get fixes

Only the [latest release](https://github.com/rrgmc/mirantepages/releases/latest) gets security fixes. They come in a new release, and the [changelog](CHANGELOG.md) names them.

## Known limits

- **Plugins:** install only plugins that you trust. The [sandbox](docs/web-views.md#plugin-pages) protects you from a plugin's mistakes, not from a plugin written to do harm. A way for a web page, or for the data that a plugin shows, to get around the sandbox is a vulnerability.
- **Web pages:** the app shows them with Qt WebEngine, which is built on Chromium. Report a fault in Chromium itself to [Chromium](https://www.chromium.org/Home/chromium-security/reporting-security-bugs/), and one in Qt to [Qt](https://wiki.qt.io/Qt_Project_Security_Policy).
