/**
 * Copyright 2026 davenonymous
 *
 * The tests of smjansson-ng.inc, run with smrunner (sm-runner) against the
 * built extension:
 *
 *     smrunner test test_smjansson_ng.smx --extensions <dist>/extensions
 *
 * Every methodmap is used as a plugin uses it and checked against what the
 * include documents: the values, the defaults of the typed getters, the
 * sharing of values, the handles the methods leave to the caller, parsing
 * and its error reports, and encoding.
 */

// no critic (ProhibitLongFiles)
#pragma semicolon 1
#pragma newdecls required

#include <sourcemod>
#include <smjansson-ng>
#include <smrunner>

/* ------------------------------------------------------------------ helpers */

/* Runs failing, which must stop with a native error containing text. */
void ExpectNativeError(Function failing, const char[] text) {
	Runner.ExpectError(text);
	Call_StartFunction(null, failing);
	Call_Finish();
}

/* Fails unless value encodes (compactly, keys sorted) to expected. */
void AssertEncodes(JsonValue value, const char[] expected) {
	char json[1024];
	int length = value.ToString(json, sizeof(json), JSON_COMPACT | JSON_SORT_KEYS);
	Assert.True(length >= 0 && length < sizeof(json), "the value can be encoded");
	Assert.StrEqual(json, expected);
}

/* Parses text, which must be valid JSON. */
JsonValue Parse(const char[] text) {
	char error[256];
	JsonValue value = JsonValue.FromString(text, 0, error, sizeof(error));
	Assert.True(value != null, "%s parses: %s", text, error);
	return value;
}

/* Parses text, which must hold a JSON object. */
JsonObject ParseObject(const char[] text) {
	char error[256];
	JsonObject obj = JsonObject.FromString(text, 0, error, sizeof(error));
	Assert.True(obj != null, "%s parses: %s", text, error);
	return obj;
}

/* Parses text, which must hold a JSON array. */
JsonArray ParseArray(const char[] text) {
	char error[256];
	JsonArray array = JsonArray.FromString(text, 0, error, sizeof(error));
	Assert.True(array != null, "%s parses: %s", text, error);
	return array;
}

/* A string of the single byte 0xFF, which is not UTF-8. */
void InvalidUtf8(char[] buffer, int maxlength) {
	Assert.True(maxlength >= 2);
	buffer[0] = 0xFF;
	buffer[1] = '\0';
}

/* Whether a file of SourceMod's error log contains text. */
bool ErrorLogContains(const char[] text) {
	char logs[PLATFORM_MAX_PATH];
	BuildPath(Path_SM, logs, sizeof(logs), "logs");
	DirectoryListing listing = OpenDirectory(logs);
	if (listing == null) {
		return false;
	}

	bool found = false;
	char name[PLATFORM_MAX_PATH];
	FileType type;
	while (!found && listing.GetNext(name, sizeof(name), type)) {
		if (type == FileType_File && StrContains(name, "errors_") == 0) {
			found = FileContains(logs, name, text);
		}
	}
	delete listing;
	return found;
}

bool FileContains(const char[] folder, const char[] name, const char[] text) {
	char path[PLATFORM_MAX_PATH];
	Format(path, sizeof(path), "%s/%s", folder, name);
	File file = OpenFile(path, "r");
	if (file == null) {
		return false;
	}

	bool found = false;
	char line[1024];
	while (!found && file.ReadLine(line, sizeof(line))) {
		found = StrContains(line, text) != -1;
	}
	delete file;
	return found;
}

void WriteTextFile(const char[] path, const char[] text) {
	File file = OpenFile(path, "w");
	Assert.True(file != null, "%s can be written", path);
	file.WriteString(text, false);
	delete file;
}

/* ------------------------------------------------------------ plain values */

public void Test_EveryKindHasItsType() {
	JsonValue values[8];
	values[0] = new JsonObject();
	values[1] = new JsonArray();
	values[2] = new JsonString("text");
	values[3] = new JsonInteger(1);
	values[4] = new JsonReal(1.5);
	values[5] = new JsonBool(true);
	values[6] = new JsonBool(false);
	values[7] = new JsonNull();

	JsonType expected[8] = {
		JsonType_Object, JsonType_Array, JsonType_String, JsonType_Integer, JsonType_Real, JsonType_True,
		JsonType_False, JsonType_Null
	};
	for (int i = 0; i < sizeof(values); i++) {
		Assert.Equal(values[i].Type, expected[i], "value %d", i);
		Assert.Equal(view_as<int>(values[i].Type), view_as<int>(json_typeof(values[i])), "same as json_type");
		delete values[i];
	}
}

public void Test_StringReadsAndChangesItsText() {
	JsonString str = new JsonString("Jansson");
	char text[4];
	Assert.Equal(str.GetValue(text, sizeof(text)), 7, "the length of the whole text");
	Assert.StrEqual(text, "Jan");

	Assert.True(str.SetValue("ok"));
	char whole[16];
	Assert.Equal(str.GetValue(whole, sizeof(whole)), 2);
	Assert.StrEqual(whole, "ok");
	delete str;
}

public void Test_StringRefusesInvalidUtf8() {
	ExpectNativeError(CreateInvalidString, "JSON strings must be valid UTF-8");
}

void CreateInvalidString() {
	char invalid[2];
	InvalidUtf8(invalid, sizeof(invalid));
	JsonString str = new JsonString(invalid);
	delete str;
}

public void Test_StringKeepsItsTextWhenTheNewOneIsInvalid() {
	JsonString str = new JsonString("kept");
	char invalid[2];
	InvalidUtf8(invalid, sizeof(invalid));
	Assert.False(str.SetValue(invalid));
	AssertEncodes(str, "\"kept\"");
	delete str;
}

public void Test_NumbersReadAndChangeTheirValue() {
	JsonInteger integer = new JsonInteger(41);
	Assert.Equal(integer.Value, 41);
	integer.Value = 42;
	AssertEncodes(integer, "42");

	JsonReal real = new JsonReal(0.5);
	Assert.FloatEqual(real.Value, 0.5);
	real.Value = 2.25;
	AssertEncodes(real, "2.25");

	delete integer;
	delete real;
}

public void Test_BoolAndNullHoldTheirValue() {
	JsonBool yes = new JsonBool(true);
	JsonBool no = new JsonBool(false);
	JsonNull nothing = new JsonNull();
	Assert.True(yes.Value);
	Assert.False(no.Value);
	AssertEncodes(yes, "true");
	AssertEncodes(no, "false");
	AssertEncodes(nothing, "null");
	delete yes;
	delete no;
	delete nothing;
}

public void Test_EqualsComparesTheContents() {
	JsonValue first = Parse("{\"a\": [1, 2.5, \"x\"], \"b\": null}");
	JsonValue second = Parse("{\"b\": null, \"a\": [1, 2.5, \"x\"]}");
	JsonValue other = Parse("{\"a\": [1.0, 2.5, \"x\"], \"b\": null}");
	Assert.True(first.Equals(second), "the order of keys does not matter");
	Assert.False(first.Equals(other), "an integer is not equal to a real");
	delete first;
	delete second;
	delete other;
}

/* ------------------------------------------------------------------ objects */

public void Test_ObjectStoresAndReadsPlainValues() {
	JsonObject obj = new JsonObject();
	Assert.True(obj.SetString("name", "Jansson"));
	Assert.True(obj.SetInt("count", 3));
	Assert.True(obj.SetFloat("ratio", 0.5));
	Assert.True(obj.SetBool("on", true));
	Assert.True(obj.SetNull("none"));
	Assert.Equal(obj.Size, 5);

	char name[16];
	Assert.Equal(obj.GetString("name", name, sizeof(name)), 7);
	Assert.StrEqual(name, "Jansson");
	Assert.Equal(obj.GetInt("count"), 3);
	Assert.FloatEqual(obj.GetFloat("ratio"), 0.5);
	Assert.True(obj.GetBool("on"));
	AssertEncodes(obj, "{\"count\":3,\"name\":\"Jansson\",\"none\":null,\"on\":true,\"ratio\":0.5}");

	Assert.True(obj.SetInt("count", 4), "replaces the value");
	Assert.Equal(obj.GetInt("count"), 4);
	Assert.Equal(obj.Size, 5);
	delete obj;
}

public void Test_ObjectGettersReturnTheDefaultForAMissingKey() {
	JsonObject obj = new JsonObject();
	char text[16];
	Assert.Equal(obj.GetString("missing", text, sizeof(text), "fallback"), -1);
	Assert.StrEqual(text, "fallback");
	Assert.Equal(obj.GetInt("missing", 27015), 27015);
	Assert.FloatEqual(obj.GetFloat("missing", 1.5), 1.5);
	Assert.True(obj.GetBool("missing", true));
	Assert.Equal(obj.GetObject("missing"), view_as<JsonObject>(null));
	Assert.Equal(obj.GetArray("missing"), view_as<JsonArray>(null));
	Assert.Equal(obj.Get("missing"), view_as<JsonValue>(null));
	delete obj;
}

public void Test_ObjectGettersReturnTheDefaultForJsonNull() {
	JsonObject obj = ParseObject("{\"v\": null}");
	char text[16];
	Assert.Equal(obj.GetString("v", text, sizeof(text), "fallback"), -1);
	Assert.StrEqual(text, "fallback");
	Assert.Equal(obj.GetInt("v", 7), 7);
	Assert.FloatEqual(obj.GetFloat("v", 7.5), 7.5);
	Assert.True(obj.GetBool("v", true));
	Assert.Equal(obj.GetObject("v"), view_as<JsonObject>(null));
	Assert.Equal(obj.GetArray("v"), view_as<JsonArray>(null));
	delete obj;
}

public void Test_ObjectGettersReturnTheDefaultForAnotherType() {
	JsonObject obj = ParseObject("{\"s\": \"text\", \"i\": 5, \"r\": 1.0, \"b\": false, \"o\": {}, \"a\": []}");
	char text[16];
	Assert.Equal(obj.GetString("i", text, sizeof(text), "fallback"), -1);
	Assert.StrEqual(text, "fallback");
	Assert.Equal(obj.GetInt("r", -1), -1, "a real is no integer");
	Assert.Equal(obj.GetInt("s", -1), -1);
	Assert.FloatEqual(obj.GetFloat("i", -1.0), 5.0, 0.0001, "an integer is a number");
	Assert.FloatEqual(obj.GetFloat("b", -1.0), -1.0);
	Assert.True(obj.GetBool("s", true), "a string is no boolean");
	Assert.False(obj.GetBool("b", true));
	Assert.Equal(obj.GetObject("a"), view_as<JsonObject>(null));
	Assert.Equal(obj.GetArray("o"), view_as<JsonArray>(null));
	delete obj;
}

public void Test_ObjectGetStringReportsCutOffText() {
	JsonObject obj = ParseObject("{\"long\": \"abcdefgh\"}");
	char text[4];
	Assert.Equal(obj.GetString("long", text, sizeof(text)), 8);
	Assert.StrEqual(text, "abc");
	delete obj;
}

public void Test_GetBoolReadsIntegers() {
	JsonObject obj = ParseObject("{\"one\": 1, \"zero\": 0, \"five\": -5, \"real\": 1.0}");
	Assert.True(obj.GetBool("one"));
	Assert.False(obj.GetBool("zero", true));
	Assert.True(obj.GetBool("five"), "any integer but 0 is true");
	Assert.True(obj.GetBool("real", true), "a real is no boolean");
	Assert.False(obj.GetBool("real", false));
	delete obj;

	JsonArray array = ParseArray("[1, 0, \"1\"]");
	Assert.True(array.GetBool(0));
	Assert.False(array.GetBool(1, true));
	Assert.True(array.GetBool(2, true), "a string is no boolean");
	delete array;
}

public void Test_ObjectTellsAMissingKeyFromJsonNull() {
	JsonObject obj = ParseObject("{\"none\": null, \"list\": []}");
	Assert.True(obj.HasKey("none"));
	Assert.False(obj.HasValue("none"), "JSON null is no value");
	Assert.True(obj.HasValue("list"));
	Assert.False(obj.HasValue("missing"));
	Assert.False(obj.HasKey("missing"));
	Assert.Equal(obj.TypeOf("none"), JsonType_Null);
	Assert.Equal(obj.TypeOf("list"), JsonType_Array);
	Assert.Equal(obj.TypeOf("missing"), JsonType_Missing);
	delete obj;
}

public void Test_ObjectKeysAreNotPaths() {
	JsonObject obj = ParseObject("{\"a\": {\"b\": 1}, \"a.b\": 2}");
	Assert.Equal(obj.GetInt("a.b"), 2);
	delete obj;
}

public void Test_ObjectSharesTheValuesItReturns() {
	JsonObject obj = ParseObject("{\"inner\": {\"x\": 1}, \"list\": [1]}");
	JsonObject inner = obj.GetObject("inner");
	inner.SetInt("x", 2);
	JsonArray list = obj.GetArray("list");
	list.PushInt(2);
	delete inner;
	delete list;

	AssertEncodes(obj, "{\"inner\":{\"x\":2},\"list\":[1,2]}");
	delete obj;
}

public void Test_ObjectSetLeavesTheHandleToTheCaller() {
	JsonObject obj = new JsonObject();
	JsonArray list = new JsonArray();
	Assert.True(obj.Set("list", list));
	list.PushInt(1);
	AssertEncodes(obj, "{\"list\":[1]}");
	AssertEncodes(list, "[1]");
	delete list;
	AssertEncodes(obj, "{\"list\":[1]}");
	delete obj;
}

public void Test_ObjectRefusesKeysAndStringsThatAreNotUtf8() {
	JsonObject obj = new JsonObject();
	char invalid[2];
	InvalidUtf8(invalid, sizeof(invalid));
	Assert.False(obj.SetString("key", invalid), "the value is not UTF-8");
	Assert.False(obj.SetInt(invalid, 1), "the key is not UTF-8");
	Assert.Equal(obj.Size, 0);
	delete obj;
}

public void Test_ObjectRemovesAndClearsKeys() {
	JsonObject obj = ParseObject("{\"a\": 1, \"b\": 2, \"c\": 3}");
	JsonValue removed = obj.Get("a");
	Assert.True(obj.Remove("a"));
	Assert.False(obj.Remove("a"), "the key is gone");
	AssertEncodes(removed, "1");
	delete removed;
	Assert.Equal(obj.Size, 2);

	obj.Clear();
	Assert.Equal(obj.Size, 0);
	delete obj;
}

public void Test_ObjectUpdatesFromAnotherObject() {
	JsonObject other = ParseObject("{\"a\": 10, \"c\": 30}");

	JsonObject all = ParseObject("{\"a\": 1, \"b\": 2}");
	all.Update(other);
	AssertEncodes(all, "{\"a\":10,\"b\":2,\"c\":30}");

	JsonObject existing = ParseObject("{\"a\": 1, \"b\": 2}");
	existing.UpdateExisting(other);
	AssertEncodes(existing, "{\"a\":10,\"b\":2}");

	JsonObject missing = ParseObject("{\"a\": 1, \"b\": 2}");
	missing.UpdateMissing(other);
	AssertEncodes(missing, "{\"a\":1,\"b\":2,\"c\":30}");

	AssertEncodes(other, "{\"a\":10,\"c\":30}");
	delete other;
	delete all;
	delete existing;
	delete missing;
}

public void Test_ObjectUpdateRecursiveMergesNestedObjects() {
	JsonObject obj = ParseObject("{\"server\": {\"name\": \"a\", \"port\": 1}, \"list\": [1]}");
	JsonObject other = ParseObject("{\"server\": {\"port\": 2}, \"list\": [2]}");
	obj.UpdateRecursive(other);
	AssertEncodes(obj, "{\"list\":[2],\"server\":{\"name\":\"a\",\"port\":2}}");
	delete obj;
	delete other;
}

public void Test_IterateVisitsEveryKeyInOrder() {
	JsonObject obj = ParseObject("{\"z\": 1, \"a\": 2, \"m\": 3}");
	char keys[64];
	int sum = 0;
	for (JsonObjectIterator it = obj.Iterate(); it != null; it = it.Next(obj)) {
		char key[8];
		Assert.Equal(it.GetKey(key, sizeof(key)), 1);
		StrCat(keys, sizeof(keys), key);
		JsonInteger value = view_as<JsonInteger>(it.GetValue());
		sum += value.Value;
		delete value;
	}
	Assert.StrEqual(keys, "zam");
	Assert.Equal(sum, 6);
	delete obj;
}

public void Test_IterateReturnsNullForAnEmptyObject() {
	JsonObject obj = new JsonObject();
	Assert.Equal(obj.Iterate(), view_as<JsonObjectIterator>(null));
	delete obj;
}

public void Test_IteratorReplacesTheValueAtItsKey() {
	JsonObject obj = ParseObject("{\"a\": 1, \"b\": 2}");
	JsonObjectIterator it = obj.Iterate();
	JsonString replacement = new JsonString("new");
	it.SetValue(obj, replacement);
	delete replacement;
	delete it;
	AssertEncodes(obj, "{\"a\":\"new\",\"b\":2}");
	delete obj;
}

public void Test_ObjectCopiesShallowAndDeep() {
	JsonObject obj = ParseObject("{\"inner\": {\"x\": 1}}");
	JsonObject shallow = obj.Copy();
	JsonObject deep = obj.DeepCopy();

	JsonObject inner = obj.GetObject("inner");
	inner.SetInt("x", 2);
	delete inner;

	AssertEncodes(shallow, "{\"inner\":{\"x\":2}}");
	AssertEncodes(deep, "{\"inner\":{\"x\":1}}");
	delete obj;
	delete shallow;
	delete deep;
}

/* ------------------------------------------------------------------- arrays */

public void Test_ArrayAppendsAndReadsPlainValues() {
	JsonArray array = new JsonArray();
	Assert.True(array.PushString("text"));
	array.PushInt(3);
	array.PushFloat(0.5);
	array.PushBool(true);
	array.PushNull();
	Assert.Equal(array.Length, 5);

	char text[16];
	Assert.Equal(array.GetString(0, text, sizeof(text)), 4);
	Assert.StrEqual(text, "text");
	Assert.Equal(array.GetInt(1), 3);
	Assert.FloatEqual(array.GetFloat(2), 0.5);
	Assert.True(array.GetBool(3));
	Assert.Equal(array.TypeOf(4), JsonType_Null);
	AssertEncodes(array, "[\"text\",3,0.5,true,null]");
	delete array;
}

public void Test_ArrayGettersReturnTheDefaultOutOfRange() {
	JsonArray array = ParseArray("[1, null, \"x\"]");
	char text[16];
	Assert.Equal(array.GetString(3, text, sizeof(text), "fallback"), -1);
	Assert.StrEqual(text, "fallback");
	Assert.Equal(array.GetInt(-1, 9), 9);
	Assert.Equal(array.GetInt(1, 9), 9, "JSON null");
	Assert.Equal(array.GetInt(2, 9), 9, "another type");
	Assert.FloatEqual(array.GetFloat(5, 2.5), 2.5);
	Assert.True(array.GetBool(5, true));
	Assert.Equal(array.GetObject(0), view_as<JsonObject>(null));
	Assert.Equal(array.GetArray(0), view_as<JsonArray>(null));
	Assert.Equal(array.Get(3), view_as<JsonValue>(null));
	Assert.Equal(array.TypeOf(3), JsonType_Missing);
	Assert.Equal(array.TypeOf(-1), JsonType_Missing);
	delete array;
}

public void Test_ArrayReplacesOnlyExistingElements() {
	JsonArray array = ParseArray("[1, 2, 3, 4, 5, 6]");
	Assert.True(array.SetString(0, "a"));
	Assert.True(array.SetInt(1, 20));
	Assert.True(array.SetFloat(2, 1.5));
	Assert.True(array.SetBool(3, false));
	Assert.True(array.SetNull(4));
	JsonObject obj = new JsonObject();
	Assert.True(array.Set(5, obj));
	delete obj;
	AssertEncodes(array, "[\"a\",20,1.5,false,null,{}]");

	Assert.False(array.SetInt(6, 1), "index 6 is past the end");
	Assert.False(array.SetNull(-1));
	Assert.Equal(array.Length, 6);
	delete array;
}

public void Test_ArrayRefusesStringsThatAreNotUtf8() {
	JsonArray array = ParseArray("[1]");
	char invalid[2];
	InvalidUtf8(invalid, sizeof(invalid));
	Assert.False(array.PushString(invalid));
	Assert.False(array.SetString(0, invalid));
	AssertEncodes(array, "[1]");
	delete array;
}

public void Test_ArrayInsertsRemovesAndClears() {
	JsonArray array = ParseArray("[1, 3]");
	JsonInteger two = new JsonInteger(2);
	Assert.True(array.Insert(1, two));
	Assert.True(array.Insert(3, two), "at Length appends");
	Assert.False(array.Insert(5, two), "past Length");
	delete two;
	AssertEncodes(array, "[1,2,3,2]");

	Assert.True(array.Remove(3));
	Assert.False(array.Remove(3));
	AssertEncodes(array, "[1,2,3]");

	array.Clear();
	Assert.Equal(array.Length, 0);
	delete array;
}

public void Test_ArraySharesTheValuesItIsGivenAndReturns() {
	JsonArray array = new JsonArray();
	JsonObject obj = new JsonObject();
	array.Push(obj);
	obj.SetInt("x", 1);
	delete obj;
	AssertEncodes(array, "[{\"x\":1}]");

	JsonObject first = array.GetObject(0);
	first.SetInt("x", 2);
	delete first;
	AssertEncodes(array, "[{\"x\":2}]");
	delete array;
}

public void Test_ArrayExtendsWithAnotherArray() {
	JsonArray array = ParseArray("[1]");
	JsonArray other = ParseArray("[2, [3]]");
	array.Extend(other);
	AssertEncodes(array, "[1,2,[3]]");
	AssertEncodes(other, "[2,[3]]");
	delete array;
	delete other;
}

public void Test_ArrayCopiesShallowAndDeep() {
	JsonArray array = ParseArray("[[1]]");
	JsonArray shallow = array.Copy();
	JsonArray deep = array.DeepCopy();
	JsonValue copy = view_as<JsonValue>(array).DeepCopy();

	JsonArray inner = array.GetArray(0);
	inner.PushInt(2);
	delete inner;

	AssertEncodes(shallow, "[[1,2]]");
	AssertEncodes(deep, "[[1]]");
	AssertEncodes(copy, "[[1]]");
	delete array;
	delete shallow;
	delete deep;
	delete copy;
}

/* ------------------------------------------------------- parsing, encoding */

public void Test_FromStringAcceptsAnyValueAtTheTopLevel() {
	JsonValue number = Parse("42");
	Assert.Equal(number.Type, JsonType_Integer);
	JsonValue text = Parse("\"x\"");
	Assert.Equal(text.Type, JsonType_String);
	delete number;
	delete text;
}

public void Test_FromStringReportsTheReasonWithLineAndColumn() {
	char error[256];
	Assert.Equal(JsonValue.FromString("[1,\n2,,]", 0, error, sizeof(error)), view_as<JsonValue>(null));
	Assert.StrEqual(error, "unexpected token near ',' (line 2, column 3)");
}

public void Test_ParsingLogsNothing() {
	Assert.Equal(JsonValue.FromString("{\"ng\": }"), view_as<JsonValue>(null));
	Assert.Equal(JsonValue.FromFile("cfg/ng-missing.json"), view_as<JsonValue>(null));
	Assert.Equal(JsonObject.FromString("[1]"), view_as<JsonObject>(null));
	Assert.Equal(JsonArray.FromString("{}"), view_as<JsonArray>(null));
	Assert.False(ErrorLogContains("Error in line"), "no parse error is logged");
	Assert.False(ErrorLogContains("ng-missing.json"), "no missing file is logged");
	Assert.False(ErrorLogContains("at the top level"), "no other top-level value is logged");
}

public void Test_FromStringPassesTheFlagsOn() {
	char error[256];
	JsonValue value = JsonValue.FromString("{\"a\": 1, \"a\": 2}", JSON_REJECT_DUPLICATES, error, sizeof(error));
	Assert.Equal(value, view_as<JsonValue>(null));
	Assert.True(StrContains(error, "duplicate object key") != -1, "%s", error);
}

public void Test_ObjectFromStringRefusesAnotherTopLevelValue() {
	char error[256];
	Assert.Equal(JsonObject.FromString("[1]", 0, error, sizeof(error)), view_as<JsonObject>(null));
	Assert.StrEqual(error, "expected a JSON object at the top level");
}

public void Test_ArrayFromStringRefusesAnotherTopLevelValue() {
	char error[256];
	Assert.Equal(JsonArray.FromString("{}", 0, error, sizeof(error)), view_as<JsonArray>(null));
	Assert.StrEqual(error, "expected a JSON array at the top level");
}

public void Test_ToStringWritesAnyValueAndTakesFlags() {
	JsonValue text = Parse("\"a/b\"");
	char json[32];
	Assert.Equal(text.ToString(json, sizeof(json)), 5);
	Assert.StrEqual(json, "\"a/b\"");
	Assert.Equal(text.ToString(json, sizeof(json), JSON_ESCAPE_SLASH), 6);
	Assert.StrEqual(json, "\"a\\/b\"");
	delete text;

	JsonObject obj = ParseObject("{\"b\": 1, \"a\": [2]}");
	Assert.Equal(obj.ToString(json, sizeof(json)), 18);
	Assert.StrEqual(json, "{\"b\": 1, \"a\": [2]}");
	Assert.Equal(obj.ToString(json, 4), 18, "the length of the whole text when it is cut off");
	delete obj;
}

public void Test_FilesRoundTrip() {
	JsonObject obj = ParseObject("{\"from\": \"file\", \"n\": 1}");
	Assert.True(obj.ToFile("cfg/smjansson-ng-test.json", JSON_INDENT(2)));
	delete obj;

	char error[256];
	JsonObject loaded = JsonObject.FromFile("cfg/smjansson-ng-test.json", 0, error, sizeof(error));
	Assert.True(loaded != null, "the file parses: %s", error);
	AssertEncodes(loaded, "{\"from\":\"file\",\"n\":1}");
	delete loaded;

	JsonValue value = JsonValue.FromFile("cfg/smjansson-ng-test.json");
	Assert.Equal(value.Type, JsonType_Object);
	delete value;

	Assert.Equal(JsonArray.FromFile("cfg/smjansson-ng-test.json", 0, error, sizeof(error)), view_as<JsonArray>(null));
	Assert.StrEqual(error, "expected a JSON array at the top level");
	DeleteFile("cfg/smjansson-ng-test.json");
}

public void Test_FromFileAcceptsAnyValueAtTheTopLevel() {
	WriteTextFile("cfg/smjansson-ng-scalar.json", "42");
	JsonValue number = JsonValue.FromFile("cfg/smjansson-ng-scalar.json");
	Assert.Equal(number.Type, JsonType_Integer);
	delete number;
	DeleteFile("cfg/smjansson-ng-scalar.json");
}

public void Test_FromFileReportsAMissingFileWithoutALine() {
	char error[256];
	Assert.Equal(JsonValue.FromFile("cfg/ng-missing.json", 0, error, sizeof(error)), view_as<JsonValue>(null));
	Assert.True(StrContains(error, "ng-missing.json") != -1, "%s", error);
	Assert.Equal(StrContains(error, "(line"), -1, "%s", error);
}

public void Test_FromFileReportsInvalidJsonWithLineAndColumn() {
	WriteTextFile("cfg/smjansson-ng-invalid.json", "[\n1,\n2,,\n]");
	char error[256];
	Assert.Equal(JsonArray.FromFile("cfg/smjansson-ng-invalid.json", 0, error, sizeof(error)),
	             view_as<JsonArray>(null));
	Assert.StrEqual(error, "unexpected token near ',' (line 3, column 3)");
	DeleteFile("cfg/smjansson-ng-invalid.json");
}
