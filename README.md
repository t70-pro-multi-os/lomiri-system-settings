# Lomiri System Settings

## Contributions

The upstream project is hosted on GitLab, the design on the Ubuntu wiki:
https://gitlab.com/ubports/development/core/lomiri-system-settings
https://wiki.ubuntu.com/SystemSettings

## i18n: Translating Lomiri System Settings into your Language

You can easily contribute to the localization of this project (i.e. the
translation into your language) by visiting (and signing up with) the
Hosted Weblate service:
https://hosted.weblate.org/projects/lomiri/lomiri-system-settings

The localization platform of this project is sponsored by Hosted Weblate
via their free hosting plan for Libre and Open Source Projects.

### Installing

You can use [crossbuilder](http://docs.ubports.com/en/latest/systemdev/testing-locally.html#cross-building-with-crossbuilder)
( you may need to add manually dh-translations, e.g `crossbuilder inst-foreign dh-translations)

```
crossbuilder
```

## Running the tests

Run tests within the container `crossbuilder shell` and find the generated tests, currently on `lomiri-history-service/obj-..../tests/`


## Contributing

Please read [CONTRIBUTING.md](http://docs.ubports.com/en/latest/systemdev/testing-locally.html).


## License

GPL v3.0 - see the [COPYING](COPYING) file for details

versions mentioned here are relevant to the current state of this README file. In the future, the branches and corresponding Ubuntu versions may change, so always verify the latest requirements before proceeding with your build.