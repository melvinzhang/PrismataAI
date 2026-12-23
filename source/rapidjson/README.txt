This is RapidJSON from https://github.com/Tencent/rapidjson, commit
297637bc0a0f00dc504dbc1a47ebdaa577f8ae19 (2026-11-03). The last release, 1.1.0, is from 2016
and doesn't have the later fixes, including security fixes.

Don't change the files here. To update them, choose a commit from the master branch and run
this in the root of the repository, then change the commit and date above:

    commit=297637bc0a0f00dc504dbc1a47ebdaa577f8ae19
    new=$(mktemp -d)
    curl -fL https://github.com/Tencent/rapidjson/archive/$commit.tar.gz | tar xz -C "$new" --strip-components=1
    cp source/rapidjson/README.txt "$new/include/rapidjson/"
    cp "$new/license.txt" "$new/include/rapidjson/"
    rm -r source/rapidjson
    cp -r "$new/include/rapidjson" source/rapidjson

license.txt also covers parts of RapidJSON that aren't here (bin/jsonchecker).
