#include "Settings.h"

#include <File.h>
#include <FindDirectory.h>
#include <Message.h>
#include <Path.h>

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

namespace {

// Keep the legacy storage path so saved episode paths and progress remain valid.
const char* const kFolder = "Audioaddict";
const char* const kFile = "settings";

// An empty path means the settings area could not be resolved at all.
BPath
SettingsFolder()
{
	BPath path;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &path) != B_OK)
		return BPath();
	if (path.Append(kFolder) != B_OK)
		return BPath();
	return path;
}

// The file inside that folder; empty when the folder cannot be extended.
BPath
SettingsFile(const BPath& folder)
{
	BPath path(folder);
	if (path.Append(kFile) != B_OK)
		return BPath();
	return path;
}

} // namespace

bool
Settings::Load(BMessage* message)
{
	const BPath path = SettingsFile(SettingsFolder());
	if (path.Path() == NULL)
		return false;

	// A missing file is not an error worth reporting: it is a first run.
	BFile file(path.Path(), B_READ_ONLY);
	if (file.InitCheck() != B_OK)
		return false;

	return message->Unflatten(&file) == B_OK;
}

status_t
Settings::Save(const BMessage& message)
{
	const BPath folder = SettingsFolder();
	if (folder.Path() == NULL) {
		fprintf(stderr, "settings: cannot find the settings folder\n");
		return B_ERROR;
	}

	// Only writing needs the folder to exist; reading simply fails without it.
	// mkdir() reports EEXIST once it is there, which is the normal case.
	if (mkdir(folder.Path(), 0777) != 0 && errno != EEXIST) {
		fprintf(stderr, "settings: cannot create %s: %s\n", folder.Path(),
			strerror(errno));
		return B_ERROR;
	}

	const BPath path = SettingsFile(folder);
	if (path.Path() == NULL) {
		fprintf(stderr, "settings: cannot build the path inside %s\n",
			folder.Path());
		return B_ERROR;
	}

	BFile file(path.Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	status_t status = file.InitCheck();
	if (status != B_OK) {
		fprintf(stderr, "settings: cannot open %s for writing: %s\n",
			path.Path(), strerror(errno));
		return status;
	}

	status = message.Flatten(&file);
	if (status != B_OK) {
		fprintf(stderr, "settings: cannot write %s (status %d)\n", path.Path(),
			(int)status);
		return status;
	}

	return B_OK;
}
