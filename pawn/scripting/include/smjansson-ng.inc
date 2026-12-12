/**
 * Copyright 2026 davenonymous
 *
 * Methodmaps over the natives of smjansson.inc: every kind of JSON value
 * has its own type, so the compiler tells an object from an array or a
 * string, and objects and arrays read and write plain values without
 * temporary handles.
 *
 *     JsonValue              any JSON value
 *       JsonObject           key-value pairs
 *       JsonArray            an ordered list of values
 *       JsonString           text
 *       JsonInteger          a whole number
 *       JsonReal             a floating-point number
 *       JsonBool             true or false
 *       JsonNull             null
 *     JsonObjectIterator     a position in a JsonObject
 *
 * Ownership: every handle a method returns is a new one the caller must
 * delete. A value taken from an object or array is shared with it, not
 * copied: changing it changes the tree it came from, deleting the handle
 * does not remove it. No method takes over a handle it is given; the
 * caller still deletes it.
 *
 * Reading: the typed getters (GetString, GetInt, GetFloat, GetBool,
 * GetObject, GetArray) return a default when the key or index is missing,
 * holds JSON null or holds another type. GetBool also reads an integer, 0 as
 * false and any other as true. TypeOf(), HasKey() and HasValue() tell those
 * cases apart.
 *
 * Parsing logs nothing: the reason a text or file was not parsed goes only
 * into the error buffer of FromString() and FromFile().
 *
 * Errors: every method raises an error when the handle it is called on, or
 * a handle it is given, is null, closed or not a JSON value. The compiler
 * checks the kind of a value only as far as the variable's type says: a
 * JsonValue turned into a JsonObject with view_as<JsonObject>() must hold
 * an object.
 *
 * This file includes smjansson.inc, so the json_* natives stay available,
 * and making the extension optional works the same way:
 *
 *     #undef REQUIRE_EXTENSIONS
 *     #include <smjansson-ng>
 *     #define REQUIRE_EXTENSIONS
 */

#if defined _smjansson_ng_included
#endinput
#endif
#define _smjansson_ng_included

#include <smjansson>

/**
 * The size of the buffer the parsing methods use for the error text of
 * Jansson, which is at most 159 bytes long.
 */
#define JSON_NG_ERROR_TEXT_LENGTH 160

/**
 * The size of the buffers that only test whether a native writes text. Not 1:
 * SourcePawn's StringToLocalUTF8() writes before a buffer of one byte.
 */
#define JSON_NG_PROBE_LENGTH 2

/**
 * The kind of a JSON value. The values are those of json_type, plus
 * JsonType_Missing, which JsonObject.TypeOf() and JsonArray.TypeOf()
 * return for a key or index that holds no value.
 */
enum JsonType {
	JsonType_Missing = -1,
	JsonType_Object,
	JsonType_Array,
	JsonType_String,
	JsonType_Integer,
	JsonType_Real,
	JsonType_True,
	JsonType_False,
	JsonType_Null
}

/**
 * Any JSON value. The methods of this methodmap work on every kind of
 * value; the methodmaps below add the methods of one kind.
 */
methodmap JsonValue < Handle {
	/**
	 * The kind of the value.
	 *
	 * @error                   The value is a JsonString created from
	 *                          invalid UTF-8 with json_string().
	 */
	property JsonType Type {
		public get() {
			return view_as<JsonType>(json_typeof(this));
		}
	}

	/**
	 * Tests whether two values are equal: numbers by value (an integer is
	 * never equal to a real), strings byte by byte, arrays element by
	 * element, objects by their keys and values in any order.
	 *
	 * @param other             The value to compare with.
	 * @return                  True if the values are equal.
	 */
	public bool Equals(JsonValue other) {
		return json_equal(this, other);
	}

	/**
	 * Returns a copy of the value and, for an object or array, of all
	 * values in it, so that the copy is independent of the original.
	 *
	 * @return                  The copy.
	 */
	public JsonValue DeepCopy() {
		return view_as<JsonValue>(json_deep_copy(this));
	}

	/**
	 * Writes the value as JSON text into buffer. Any kind of value can be
	 * written, also a single string or number. Text that does not fit is
	 * cut off.
	 *
	 * @param buffer            The buffer for the JSON text.
	 * @param maxlength         The size of buffer.
	 * @param flags             Encoding flags of smjansson.inc, such as
	 *                          JSON_INDENT(4) | JSON_SORT_KEYS. Without
	 *                          flags the text is on one line.
	 * @error                   Unsupported flags.
	 * @return                  The length of the whole JSON text in bytes,
	 *                          larger than or equal to maxlength if it was
	 *                          cut off.
	 */
	public int ToString(char[] buffer, int maxlength, int flags = 0) {
		return json_dump_ex(this, buffer, maxlength, flags | JSON_ENCODE_ANY);
	}

	/**
	 * Writes the value as JSON text into a file, which is overwritten if it
	 * exists. Missing directories are not created.
	 *
	 * @param path              The file, relative to the game directory (as
	 *                          BuildPath() returns it). Prefix an absolute
	 *                          path with "file://".
	 * @param flags             Encoding flags, as for ToString().
	 * @error                   Unsupported flags.
	 * @return                  True on success, false if the file can not
	 *                          be written.
	 */
	public bool ToFile(const char[] path, int flags = 0) {
		return json_dump_file_ex(this, path, flags | JSON_ENCODE_ANY);
	}

	/**
	 * Parses JSON text. Any kind of value is accepted at the top level.
	 *
	 * @param text              The JSON text.
	 * @param flags             Decoding flags of smjansson.inc, such as
	 *                          JSON_REJECT_DUPLICATES.
	 * @param error             The buffer for the reason the text was not
	 *                          parsed, such as "unexpected token near ','
	 *                          (line 2, column 3)". Nothing is logged.
	 * @param errorLength       The size of error; 0 to leave it out.
	 * @error                   Unsupported flags.
	 * @return                  The value, or null if the text is not valid
	 *                          JSON.
	 */
	public static JsonValue FromString(const char[] text, int flags = 0, char[] error = "", int errorLength = 0) {
		char reason[JSON_NG_ERROR_TEXT_LENGTH];
		int line;
		int column;
		Handle value = json_load_ex(text, reason, sizeof(reason), line, column, flags | JSON_DECODE_ANY);
		if (value == null) {
			JsonNg_FormatError_(error, errorLength, reason, line, column);
		}
		return view_as<JsonValue>(value);
	}

	/**
	 * Parses the JSON text in a file. Any kind of value is accepted at the
	 * top level.
	 *
	 * @param path              The file, relative to the game directory (as
	 *                          BuildPath() returns it). Prefix an absolute
	 *                          path with "file://".
	 * @param flags             Decoding flags, as for FromString().
	 * @param error             The buffer for the reason the file was not
	 *                          parsed, as for FromString(); a file that can
	 *                          not be opened is reported without a line.
	 *                          Nothing is logged.
	 * @param errorLength       The size of error; 0 to leave it out.
	 * @error                   Unsupported flags.
	 * @return                  The value, or null if the file can not be
	 *                          opened or holds no valid JSON.
	 */
	public static JsonValue FromFile(const char[] path, int flags = 0, char[] error = "", int errorLength = 0) {
		char file[PLATFORM_MAX_PATH];
		strcopy(file, sizeof(file), path);
		char reason[JSON_NG_ERROR_TEXT_LENGTH];
		int line;
		int column;
		Handle value = json_load_file_ex(file, reason, sizeof(reason), line, column, flags | JSON_DECODE_ANY);
		if (value == null) {
			JsonNg_FormatError_(error, errorLength, reason, line, column);
		}
		return view_as<JsonValue>(value);
	}
}

/**
 * A JSON object: key-value pairs with unique keys. The keys are kept in the
 * order they were added (for parsed text: the order in the text). Keys are
 * used as they are: "a.b" is a key named "a.b", not a path.
 */
methodmap JsonObject < JsonValue {
	/**
	 * Creates an empty object.
	 */
	public JsonObject() {
		return view_as<JsonObject>(json_object());
	}

	/**
	 * The number of keys.
	 */
	property int Size {
		public get() {
			return json_object_size(this);
		}
	}

	/**
	 * Tests whether the object has a key, also one that holds JSON null.
	 *
	 * @param key               The key.
	 * @return                  True if the key exists.
	 */
	public bool HasKey(const char[] key) {
		Handle value = json_object_get(this, key);
		if (value == null) {
			return false;
		}
		delete value;
		return true;
	}

	/**
	 * Tests whether a key holds a value that is not JSON null.
	 *
	 * @param key               The key.
	 * @return                  True if the key exists and does not hold
	 *                          JSON null.
	 */
	public bool HasValue(const char[] key) {
		JsonType type = JsonNg_TypeOf_(json_object_get(this, key));
		return type != JsonType_Missing && type != JsonType_Null;
	}

	/**
	 * Returns the kind of the value of a key.
	 *
	 * @param key               The key.
	 * @return                  The kind of the value, or JsonType_Missing
	 *                          if the key does not exist.
	 */
	public JsonType TypeOf(const char[] key) {
		return JsonNg_TypeOf_(json_object_get(this, key));
	}

	/**
	 * Returns the value of a key. It is shared with the object.
	 *
	 * @param key               The key.
	 * @return                  The value, or null if the key does not exist.
	 */
	public JsonValue Get(const char[] key) {
		return view_as<JsonValue>(json_object_get(this, key));
	}

	/**
	 * Returns the object stored under a key. It is shared with this object.
	 *
	 * @param key               The key.
	 * @return                  The object, or null if the key does not exist
	 *                          or holds no object.
	 */
	public JsonObject GetObject(const char[] key) {
		return view_as<JsonObject>(JsonNg_OnlyOfType_(json_object_get(this, key), JsonType_Object));
	}

	/**
	 * Returns the array stored under a key. It is shared with the object.
	 *
	 * @param key               The key.
	 * @return                  The array, or null if the key does not exist
	 *                          or holds no array.
	 */
	public JsonArray GetArray(const char[] key) {
		return view_as<JsonArray>(JsonNg_OnlyOfType_(json_object_get(this, key), JsonType_Array));
	}

	/**
	 * Copies the string stored under a key into buffer, or defaultValue if
	 * the key does not exist or holds no string. Text that does not fit is
	 * cut off, never in the middle of a UTF-8 character.
	 *
	 * @param key               The key.
	 * @param buffer            The buffer for the string.
	 * @param maxlength         The size of buffer.
	 * @param defaultValue      The text to copy when there is no string.
	 * @return                  The length of the whole string in bytes
	 *                          (larger than or equal to maxlength if it was
	 *                          cut off), or -1 if defaultValue was copied.
	 */
	public int GetString(const char[] key, char[] buffer, int maxlength, const char[] defaultValue = "") {
		return JsonNg_StringOf_(json_object_get(this, key), buffer, maxlength, defaultValue);
	}

	/**
	 * Returns the integer stored under a key. Integers beyond 32 bits come
	 * back as their lowest 32 bits.
	 *
	 * @param key               The key.
	 * @param defaultValue      The value to return when there is no integer.
	 * @return                  The integer, or defaultValue if the key does
	 *                          not exist or holds no integer (also for a
	 *                          real such as 1.0).
	 */
	public int GetInt(const char[] key, int defaultValue = 0) {
		return JsonNg_IntOf_(json_object_get(this, key), defaultValue);
	}

	/**
	 * Returns the number stored under a key, an integer or a real.
	 *
	 * @param key               The key.
	 * @param defaultValue      The value to return when there is no number.
	 * @return                  The number, or defaultValue if the key does
	 *                          not exist or holds no number.
	 */
	public float GetFloat(const char[] key, float defaultValue = 0.0) {
		return JsonNg_FloatOf_(json_object_get(this, key), defaultValue);
	}

	/**
	 * Returns the boolean stored under a key. An integer counts as a boolean:
	 * 0 is false, any other integer true.
	 *
	 * @param key               The key.
	 * @param defaultValue      The value to return when there is no boolean.
	 * @return                  The boolean, or defaultValue if the key does
	 *                          not exist or holds neither true, false nor an
	 *                          integer.
	 */
	public bool GetBool(const char[] key, bool defaultValue = false) {
		return JsonNg_BoolOf_(json_object_get(this, key), defaultValue);
	}

	/**
	 * Stores a value under a key, replacing the value it had. The value is
	 * shared, not copied; the caller still deletes its handle.
	 *
	 * @param key               The key, valid UTF-8.
	 * @param value             The value.
	 * @return                  True on success, false if key is not valid
	 *                          UTF-8.
	 */
	public bool Set(const char[] key, JsonValue value) {
		return json_object_set(this, key, value);
	}

	/**
	 * Stores a string under a key, replacing the value it had.
	 *
	 * @param key               The key, valid UTF-8.
	 * @param value             The string, valid UTF-8.
	 * @return                  True on success, false if key or value is not
	 *                          valid UTF-8.
	 */
	public bool SetString(const char[] key, const char[] value) {
		return JsonNg_ObjectSetNew_(this, key, json_string(value));
	}

	/**
	 * Stores an integer under a key, replacing the value it had.
	 *
	 * @param key               The key, valid UTF-8.
	 * @param value             The integer.
	 * @return                  True on success, false if key is not valid
	 *                          UTF-8.
	 */
	public bool SetInt(const char[] key, int value) {
		return JsonNg_ObjectSetNew_(this, key, json_integer(value));
	}

	/**
	 * Stores a real under a key, replacing the value it had.
	 *
	 * @param key               The key, valid UTF-8.
	 * @param value             The number.
	 * @return                  True on success, false if key is not valid
	 *                          UTF-8.
	 */
	public bool SetFloat(const char[] key, float value) {
		return JsonNg_ObjectSetNew_(this, key, json_real(value));
	}

	/**
	 * Stores true or false under a key, replacing the value it had.
	 *
	 * @param key               The key, valid UTF-8.
	 * @param value             The boolean.
	 * @return                  True on success, false if key is not valid
	 *                          UTF-8.
	 */
	public bool SetBool(const char[] key, bool value) {
		return JsonNg_ObjectSetNew_(this, key, json_boolean(value));
	}

	/**
	 * Stores JSON null under a key, replacing the value it had.
	 *
	 * @param key               The key, valid UTF-8.
	 * @return                  True on success, false if key is not valid
	 *                          UTF-8.
	 */
	public bool SetNull(const char[] key) {
		return JsonNg_ObjectSetNew_(this, key, json_null());
	}

	/**
	 * Removes a key and its value. Handles to the value stay valid.
	 *
	 * @param key               The key.
	 * @return                  True on success, false if the key does not
	 *                          exist.
	 */
	public bool Remove(const char[] key) {
		return json_object_del(this, key);
	}

	/**
	 * Removes all keys.
	 */
	public void Clear() {
		json_object_clear(this);
	}

	/**
	 * Stores every key of other in this object, replacing the values of
	 * keys this object already has. The values are shared with other.
	 *
	 * @param other             The object to take the keys from.
	 */
	public void Update(JsonObject other) {
		json_object_update(this, other);
	}

	/**
	 * Like Update(), but only for keys this object already has.
	 *
	 * @param other             The object to take the keys from.
	 */
	public void UpdateExisting(JsonObject other) {
		json_object_update_existing(this, other);
	}

	/**
	 * Like Update(), but only for keys this object does not have yet.
	 *
	 * @param other             The object to take the keys from.
	 */
	public void UpdateMissing(JsonObject other) {
		json_object_update_missing(this, other);
	}

	/**
	 * Like Update(), but where a key holds an object in both, that object
	 * is updated in the same way instead of being replaced.
	 *
	 * @param other             The object to take the keys from.
	 */
	public void UpdateRecursive(JsonObject other) {
		json_object_update_recursive(this, other);
	}

	/**
	 * Returns an iterator at the first key, for a loop over all keys in the
	 * order they were added:
	 *
	 *     for (JsonObjectIterator it = obj.Iterate(); it != null; it = it.Next(obj)) {
	 *         it.GetKey(key, sizeof(key));
	 *         JsonValue value = it.GetValue();
	 *         // ...
	 *         delete value;
	 *     }
	 *
	 * Delete the iterator when leaving the loop early. Do not add or remove
	 * keys during the loop, and do not delete the object before the
	 * iterator.
	 *
	 * @return                  The iterator, or null if the object is empty.
	 */
	public JsonObjectIterator Iterate() {
		Handle iterator = json_object_iter(this);
		char key[JSON_NG_PROBE_LENGTH];
		if (json_object_iter_key(iterator, key, sizeof(key)) == -1) {
			delete iterator;
			return null;
		}
		return view_as<JsonObjectIterator>(iterator);
	}

	/**
	 * Returns a copy of the object that shares the values in it with this
	 * object: changing a nested object or array changes both.
	 *
	 * @return                  The copy.
	 */
	public JsonObject Copy() {
		return view_as<JsonObject>(json_copy(this));
	}

	/**
	 * Returns a copy of the object and of all values in it.
	 *
	 * @return                  The copy.
	 */
	public JsonObject DeepCopy() {
		return view_as<JsonObject>(json_deep_copy(this));
	}

	/**
	 * Parses JSON text that holds an object at the top level, as
	 * JsonValue.FromString() does.
	 *
	 * @return                  The object, or null if the text is not valid
	 *                          JSON or holds another value at the top level
	 *                          (reported as "expected a JSON object at the
	 *                          top level").
	 */
	public static JsonObject FromString(const char[] text, int flags = 0, char[] error = "", int errorLength = 0) {
		JsonValue value = JsonValue.FromString(text, flags, error, errorLength);
		return view_as<JsonObject>(JsonNg_TopLevelOfType_(value, JsonType_Object, error, errorLength));
	}

	/**
	 * Parses a JSON file that holds an object at the top level, as
	 * JsonValue.FromFile() does.
	 *
	 * @return                  The object, or null if the file can not be
	 *                          opened, holds no valid JSON or holds another
	 *                          value at the top level.
	 */
	public static JsonObject FromFile(const char[] path, int flags = 0, char[] error = "", int errorLength = 0) {
		JsonValue value = JsonValue.FromFile(path, flags, error, errorLength);
		return view_as<JsonObject>(JsonNg_TopLevelOfType_(value, JsonType_Object, error, errorLength));
	}
}

/**
 * A position in a JsonObject, see JsonObject.Iterate().
 */
methodmap JsonObjectIterator < Handle {
	/**
	 * Copies the key at the iterator into buffer. A key that does not fit
	 * is cut off.
	 *
	 * @param buffer            The buffer for the key.
	 * @param maxlength         The size of buffer.
	 * @return                  The length of the whole key in bytes, larger
	 *                          than or equal to maxlength if it was cut off.
	 */
	public int GetKey(char[] buffer, int maxlength) {
		return json_object_iter_key(this, buffer, maxlength);
	}

	/**
	 * Returns the value at the iterator. It is shared with the object.
	 *
	 * @return                  The value.
	 */
	public JsonValue GetValue() {
		return view_as<JsonValue>(json_object_iter_value(this));
	}

	/**
	 * Replaces the value at the iterator. The value is shared, not copied;
	 * the caller still deletes its handle.
	 *
	 * @param obj               The object the iterator belongs to.
	 * @param value             The new value.
	 */
	public void SetValue(JsonObject obj, JsonValue value) {
		json_object_iter_set(obj, this, value);
	}

	/**
	 * Moves on to the next key. This iterator is deleted.
	 *
	 * @param obj               The object the iterator belongs to.
	 * @return                  The iterator at the next key, or null after
	 *                          the last key.
	 */
	public JsonObjectIterator Next(JsonObject obj) {
		return view_as<JsonObjectIterator>(json_object_iter_next(obj, this));
	}
}

/**
 * A JSON array: an ordered list of values, at indexes from 0 to Length - 1.
 */
methodmap JsonArray < JsonValue {
	/**
	 * Creates an empty array.
	 */
	public JsonArray() {
		return view_as<JsonArray>(json_array());
	}

	/**
	 * The number of elements.
	 */
	property int Length {
		public get() {
			return json_array_size(this);
		}
	}

	/**
	 * Returns the kind of the element at an index.
	 *
	 * @param index             The index.
	 * @return                  The kind of the element, or JsonType_Missing
	 *                          if there is no element at index.
	 */
	public JsonType TypeOf(int index) {
		return JsonNg_TypeOf_(json_array_get(this, index));
	}

	/**
	 * Returns the element at an index. It is shared with the array.
	 *
	 * @param index             The index.
	 * @return                  The element, or null if there is no element
	 *                          at index.
	 */
	public JsonValue Get(int index) {
		return view_as<JsonValue>(json_array_get(this, index));
	}

	/**
	 * Returns the object at an index. It is shared with the array.
	 *
	 * @param index             The index.
	 * @return                  The object, or null if there is no element at
	 *                          index or it is no object.
	 */
	public JsonObject GetObject(int index) {
		return view_as<JsonObject>(JsonNg_OnlyOfType_(json_array_get(this, index), JsonType_Object));
	}

	/**
	 * Returns the array at an index. It is shared with this array.
	 *
	 * @param index             The index.
	 * @return                  The array, or null if there is no element at
	 *                          index or it is no array.
	 */
	public JsonArray GetArray(int index) {
		return view_as<JsonArray>(JsonNg_OnlyOfType_(json_array_get(this, index), JsonType_Array));
	}

	/**
	 * Copies the string at an index into buffer, or defaultValue, as
	 * JsonObject.GetString() does.
	 *
	 * @param index             The index.
	 * @param buffer            The buffer for the string.
	 * @param maxlength         The size of buffer.
	 * @param defaultValue      The text to copy when there is no string.
	 * @return                  The length of the whole string in bytes, or
	 *                          -1 if defaultValue was copied.
	 */
	public int GetString(int index, char[] buffer, int maxlength, const char[] defaultValue = "") {
		return JsonNg_StringOf_(json_array_get(this, index), buffer, maxlength, defaultValue);
	}

	/**
	 * Returns the integer at an index, as JsonObject.GetInt() does.
	 *
	 * @param index             The index.
	 * @param defaultValue      The value to return when there is no integer.
	 * @return                  The integer, or defaultValue.
	 */
	public int GetInt(int index, int defaultValue = 0) {
		return JsonNg_IntOf_(json_array_get(this, index), defaultValue);
	}

	/**
	 * Returns the number at an index, an integer or a real.
	 *
	 * @param index             The index.
	 * @param defaultValue      The value to return when there is no number.
	 * @return                  The number, or defaultValue.
	 */
	public float GetFloat(int index, float defaultValue = 0.0) {
		return JsonNg_FloatOf_(json_array_get(this, index), defaultValue);
	}

	/**
	 * Returns the boolean at an index, as JsonObject.GetBool() does: an
	 * integer counts, 0 as false and any other as true.
	 *
	 * @param index             The index.
	 * @param defaultValue      The value to return when there is no boolean.
	 * @return                  The boolean, or defaultValue.
	 */
	public bool GetBool(int index, bool defaultValue = false) {
		return JsonNg_BoolOf_(json_array_get(this, index), defaultValue);
	}

	/**
	 * Replaces the element at an index. The value is shared, not copied;
	 * the caller still deletes its handle.
	 *
	 * @param index             The index, from 0 to Length - 1.
	 * @param value             The value.
	 * @return                  True on success, false if there is no element
	 *                          at index.
	 */
	public bool Set(int index, JsonValue value) {
		return json_array_set(this, index, value);
	}

	/**
	 * Replaces the element at an index with a string.
	 *
	 * @param index             The index, from 0 to Length - 1.
	 * @param value             The string, valid UTF-8.
	 * @return                  True on success, false if there is no element
	 *                          at index or value is not valid UTF-8.
	 */
	public bool SetString(int index, const char[] value) {
		return JsonNg_ArraySetNew_(this, index, json_string(value));
	}

	/**
	 * Replaces the element at an index with an integer.
	 *
	 * @param index             The index, from 0 to Length - 1.
	 * @param value             The integer.
	 * @return                  True on success, false if there is no element
	 *                          at index.
	 */
	public bool SetInt(int index, int value) {
		return JsonNg_ArraySetNew_(this, index, json_integer(value));
	}

	/**
	 * Replaces the element at an index with a real.
	 *
	 * @param index             The index, from 0 to Length - 1.
	 * @param value             The number.
	 * @return                  True on success, false if there is no element
	 *                          at index.
	 */
	public bool SetFloat(int index, float value) {
		return JsonNg_ArraySetNew_(this, index, json_real(value));
	}

	/**
	 * Replaces the element at an index with true or false.
	 *
	 * @param index             The index, from 0 to Length - 1.
	 * @param value             The boolean.
	 * @return                  True on success, false if there is no element
	 *                          at index.
	 */
	public bool SetBool(int index, bool value) {
		return JsonNg_ArraySetNew_(this, index, json_boolean(value));
	}

	/**
	 * Replaces the element at an index with JSON null.
	 *
	 * @param index             The index, from 0 to Length - 1.
	 * @return                  True on success, false if there is no element
	 *                          at index.
	 */
	public bool SetNull(int index) {
		return JsonNg_ArraySetNew_(this, index, json_null());
	}

	/**
	 * Appends a value. It is shared, not copied; the caller still deletes
	 * its handle.
	 *
	 * @param value             The value.
	 */
	public void Push(JsonValue value) {
		json_array_append(this, value);
	}

	/**
	 * Appends a string.
	 *
	 * @param value             The string, valid UTF-8.
	 * @return                  True on success, false if value is not valid
	 *                          UTF-8.
	 */
	public bool PushString(const char[] value) {
		return JsonNg_ArrayAppendNew_(this, json_string(value));
	}

	/**
	 * Appends an integer.
	 *
	 * @param value             The integer.
	 */
	public void PushInt(int value) {
		JsonNg_ArrayAppendNew_(this, json_integer(value));
	}

	/**
	 * Appends a real.
	 *
	 * @param value             The number.
	 */
	public void PushFloat(float value) {
		JsonNg_ArrayAppendNew_(this, json_real(value));
	}

	/**
	 * Appends true or false.
	 *
	 * @param value             The boolean.
	 */
	public void PushBool(bool value) {
		JsonNg_ArrayAppendNew_(this, json_boolean(value));
	}

	/**
	 * Appends JSON null.
	 */
	public void PushNull() {
		JsonNg_ArrayAppendNew_(this, json_null());
	}

	/**
	 * Inserts a value at an index, moving the elements from there on one
	 * position back. The value is shared, not copied; the caller still
	 * deletes its handle.
	 *
	 * @param index             The index, from 0 to Length (which appends).
	 * @param value             The value.
	 * @return                  True on success, false if index is out of
	 *                          range.
	 */
	public bool Insert(int index, JsonValue value) {
		return json_array_insert(this, index, value);
	}

	/**
	 * Removes the element at an index, moving the elements after it one
	 * position forward. Handles to the element stay valid.
	 *
	 * @param index             The index.
	 * @return                  True on success, false if there is no element
	 *                          at index.
	 */
	public bool Remove(int index) {
		return json_array_remove(this, index);
	}

	/**
	 * Removes all elements.
	 */
	public void Clear() {
		json_array_clear(this);
	}

	/**
	 * Appends all elements of other. They are shared with other.
	 *
	 * @param other             The array to take the elements from.
	 */
	public void Extend(JsonArray other) {
		json_array_extend(this, other);
	}

	/**
	 * Returns a copy of the array that shares the elements with this array:
	 * changing a nested object or array changes both.
	 *
	 * @return                  The copy.
	 */
	public JsonArray Copy() {
		return view_as<JsonArray>(json_copy(this));
	}

	/**
	 * Returns a copy of the array and of all values in it.
	 *
	 * @return                  The copy.
	 */
	public JsonArray DeepCopy() {
		return view_as<JsonArray>(json_deep_copy(this));
	}

	/**
	 * Parses JSON text that holds an array at the top level, as
	 * JsonValue.FromString() does.
	 *
	 * @return                  The array, or null if the text is not valid
	 *                          JSON or holds another value at the top level
	 *                          (reported as "expected a JSON array at the
	 *                          top level").
	 */
	public static JsonArray FromString(const char[] text, int flags = 0, char[] error = "", int errorLength = 0) {
		JsonValue value = JsonValue.FromString(text, flags, error, errorLength);
		return view_as<JsonArray>(JsonNg_TopLevelOfType_(value, JsonType_Array, error, errorLength));
	}

	/**
	 * Parses a JSON file that holds an array at the top level, as
	 * JsonValue.FromFile() does.
	 *
	 * @return                  The array, or null if the file can not be
	 *                          opened, holds no valid JSON or holds another
	 *                          value at the top level.
	 */
	public static JsonArray FromFile(const char[] path, int flags = 0, char[] error = "", int errorLength = 0) {
		JsonValue value = JsonValue.FromFile(path, flags, error, errorLength);
		return view_as<JsonArray>(JsonNg_TopLevelOfType_(value, JsonType_Array, error, errorLength));
	}
}

/**
 * A JSON string, UTF-8 text without null characters.
 */
methodmap JsonString < JsonValue {
	/**
	 * Creates a string.
	 *
	 * @param value             The text, valid UTF-8.
	 * @error                   value is not valid UTF-8.
	 */
	public JsonString(const char[] value) {
		Handle str = json_string(value);
		if (!JsonNg_HoldsText_(str)) {
			delete str;
			ThrowError("JSON strings must be valid UTF-8");
		}
		return view_as<JsonString>(str);
	}

	/**
	 * Copies the text into buffer. Text that does not fit is cut off, never
	 * in the middle of a UTF-8 character.
	 *
	 * @param buffer            The buffer for the text.
	 * @param maxlength         The size of buffer.
	 * @return                  The length of the whole text in bytes,
	 *                          larger than or equal to maxlength if it was
	 *                          cut off.
	 */
	public int GetValue(char[] buffer, int maxlength) {
		return json_string_value(this, buffer, maxlength);
	}

	/**
	 * Replaces the text.
	 *
	 * @param value             The new text, valid UTF-8.
	 * @return                  True on success, false if value is not valid
	 *                          UTF-8 (the text is then not changed).
	 */
	public bool SetValue(const char[] value) {
		Handle probe = json_string(value);
		bool valid = JsonNg_HoldsText_(probe);
		delete probe;
		if (!valid) {
			return false;
		}

		int size = strlen(value) + 1;
		char[] copy = new char[size];
		strcopy(copy, size, value);
		return json_string_set(this, copy);
	}
}

/**
 * A JSON integer. Pawn integers have 32 bits: an integer beyond that, from
 * parsed text, reads as its lowest 32 bits but is written back intact.
 */
methodmap JsonInteger < JsonValue {
	/**
	 * Creates an integer.
	 *
	 * @param value             The value.
	 */
	public JsonInteger(int value) {
		return view_as<JsonInteger>(json_integer(value));
	}

	/**
	 * The value.
	 */
	property int Value {
		public get() {
			return json_integer_value(this);
		}
		public set(int value) {
			json_integer_set(this, value);
		}
	}
}

/**
 * A JSON real, a floating-point number of 64 bits. A Pawn float turned into
 * one is written with more digits than it seems to have: 0.1 becomes
 * 0.10000000149011612. Pass JSON_REAL_PRECISION(n) to ToString() or
 * ToFile() to write fewer.
 */
methodmap JsonReal < JsonValue {
	/**
	 * Creates a real.
	 *
	 * @param value             The value.
	 */
	public JsonReal(float value) {
		return view_as<JsonReal>(json_real(value));
	}

	/**
	 * The value, rounded to a Pawn float.
	 */
	property float Value {
		public get() {
			return json_real_value(this);
		}
		public set(float value) {
			json_real_set(this, value);
		}
	}
}

/**
 * JSON true or false. A boolean can not be changed.
 */
methodmap JsonBool < JsonValue {
	/**
	 * Creates true or false.
	 *
	 * @param value             The value.
	 */
	public JsonBool(bool value) {
		return view_as<JsonBool>(json_boolean(value));
	}

	/**
	 * The value.
	 */
	property bool Value {
		public get() {
			return json_typeof(this) == JSON_TRUE;
		}
	}
}

/**
 * JSON null. It is not the same as a null handle: a key that holds JSON
 * null exists.
 */
methodmap JsonNull < JsonValue {
	/**
	 * Creates JSON null.
	 */
	public JsonNull() {
		return view_as<JsonNull>(json_null());
	}
}

/**
 * Internal helpers of the methodmaps above. Those named for a value they
 * read or store take over the handle they are given, which may be null, and
 * delete it unless they return it.
 */

// Whether a handle from json_string() holds text: it holds none when the
// text given was not valid UTF-8. Does not take over the handle.
static stock bool JsonNg_HoldsText_(Handle str) {
	char probe[JSON_NG_PROBE_LENGTH];
	return json_string_value(str, probe, sizeof(probe)) != -1;
}

static stock JsonType JsonNg_TypeOf_(Handle value) {
	if (value == null) {
		return JsonType_Missing;
	}
	JsonType type = view_as<JsonType>(json_typeof(value));
	delete value;
	return type;
}

static stock Handle JsonNg_OnlyOfType_(Handle value, JsonType type) {
	if (value == null || view_as<JsonType>(json_typeof(value)) == type) {
		return value;
	}
	delete value;
	return null;
}

static stock int JsonNg_StringOf_(Handle value, char[] buffer, int maxlength, const char[] defaultValue) {
	if (value == null || json_typeof(value) != JSON_STRING) {
		delete value;
		strcopy(buffer, maxlength, defaultValue);
		return -1;
	}
	int length = json_string_value(value, buffer, maxlength);
	delete value;
	return length;
}

static stock int JsonNg_IntOf_(Handle value, int defaultValue) {
	if (value == null || json_typeof(value) != JSON_INTEGER) {
		delete value;
		return defaultValue;
	}
	int result = json_integer_value(value);
	delete value;
	return result;
}

static stock float JsonNg_FloatOf_(Handle value, float defaultValue) {
	if (value == null) {
		return defaultValue;
	}
	json_type type = json_typeof(value);
	if (type != JSON_INTEGER && type != JSON_REAL) {
		delete value;
		return defaultValue;
	}
	float result = json_number_value(value);
	delete value;
	return result;
}

static stock bool JsonNg_BoolOf_(Handle value, bool defaultValue) {
	if (value == null) {
		return defaultValue;
	}
	json_type type = json_typeof(value);
	if (type == JSON_INTEGER) {
		int number = json_integer_value(value);
		delete value;
		return number != 0;
	}
	delete value;
	if (type != JSON_TRUE && type != JSON_FALSE) {
		return defaultValue;
	}
	return type == JSON_TRUE;
}

static stock bool JsonNg_ObjectSetNew_(Handle obj, const char[] key, Handle value) {
	if (json_object_set_new(obj, key, value)) {
		return true;
	}
	delete value;
	return false;
}

static stock bool JsonNg_ArraySetNew_(Handle array, int index, Handle value) {
	if (json_array_set_new(array, index, value)) {
		return true;
	}
	delete value;
	return false;
}

static stock bool JsonNg_ArrayAppendNew_(Handle array, Handle value) {
	if (json_array_append_new(array, value)) {
		return true;
	}
	delete value;
	return false;
}

static stock Handle JsonNg_TopLevelOfType_(Handle value, JsonType type, char[] error, int errorLength) {
	if (value == null || view_as<JsonType>(json_typeof(value)) == type) {
		return value;
	}
	delete value;

	char kind[8];
	strcopy(kind, sizeof(kind), type == JsonType_Object ? "object" : "array");
	char reason[64];
	FormatEx(reason, sizeof(reason), "expected a JSON %s at the top level", kind);
	if (errorLength > 0) {
		strcopy(error, errorLength, reason);
	}
	return null;
}

static stock void JsonNg_FormatError_(char[] error, int errorLength, const char[] reason, int line, int column) {
	if (errorLength < 1) {
		return;
	}
	if (line < 1) {
		strcopy(error, errorLength, reason);
		return;
	}
	FormatEx(error, errorLength, "%s (line %d, column %d)", reason, line, column);
}
