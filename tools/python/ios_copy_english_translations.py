#!/usr/bin/env python3
import argparse
import copy
import os
import plistlib
import re
import sys
import xml.etree.ElementTree as ElementTree
from xml.parsers.expat import ExpatError

STRINGS_TOKEN = re.compile(
    r'\s+'
    r'|//[^\n]*'
    r'|/\*(?P<comment>.*?)\*/'
    r'|(?:"(?P<quoted_key>(?:\\.|[^"\\])*)"|(?P<unquoted_key>[\w.$:/-]+))\s*=\s*"(?P<value>(?:\\.|[^"\\])*)"\s*;',
    re.DOTALL)
PLACEHOLDER = re.compile(r'%(?:(\d+)\$)?[-+0#]*\d*(?:\.\d+)?((?:hh|h|ll|l|q|z|t|j|L)?[@dDiuUxXoOfFeEgGaAcCsSp])')
STRINGS_LINE = re.compile(r'^\s*"?([^"=\n]+?)"?\s*=\s*"(.*)"\s*;', re.MULTILINE)
URL = re.compile(r'https?://\S+')

def parse_strings(filepath):
    with open(filepath, 'r', encoding='utf-8-sig') as f:
        content = f.read()
    position = 0
    line_number = 1
    while position < len(content):
        token = STRINGS_TOKEN.match(content, position)
        if token is None:
            raise ValueError(f'{filepath}:{line_number}: invalid syntax')
        yield line_number, token
        line_number += content.count('\n', position, token.end())
        position = token.end()

def read(filepath):
    translations = {}
    for _, token in parse_strings(filepath):
        if token['value'] is not None:
            translations[token['quoted_key'] or token['unquoted_key']] = token['value']
        elif token['comment'] is not None:
            comment_line = f"/* {token['comment'].strip()} */"
            while comment_line in translations.keys():
                comment_line = comment_line[:2] + '*' + comment_line[2:]
            translations[comment_line] = ''
    return translations

def write(filepath, translations):
    with open(filepath, 'w') as f:
        for key, value in translations.items():
            if key[:2] == '/*' and key[-2:] == '*/':
                comment = '/* ' + key.split(' ', 1)[1]
                f.write(f'{comment}\n')
            else:
                f.write(f'"{key}" = "{value}";\n')
    
def merge_stringsdict(source, translation, translation_filepath):
    format_key = 'NSStringLocalizedFormatKey'
    variable_key = 'nevertranslate'
    metadata_keys = ('NSStringFormatSpecTypeKey', 'NSStringFormatValueTypeKey')

    for entry_key, source_entry in source.items():
        if entry_key not in translation:
            translation[entry_key] = copy.deepcopy(source_entry)
            continue

        translation_entry = translation[entry_key]
        if not isinstance(translation_entry, dict):
            translation[entry_key] = copy.deepcopy(source_entry)
            continue

        if format_key not in translation_entry:
            translation_entry[format_key] = source_entry[format_key]

        translation_variable = translation_entry.get(variable_key)
        if not isinstance(translation_variable, dict):
            translation_entry[variable_key] = copy.deepcopy(source_entry[variable_key])
        else:
            # Copy required metadata if not present
            # Needed until this PR is deployed to Codeberg Translate: https://github.com/translate/translate/pull/6541
            for metadata_key in metadata_keys:
                if metadata_key not in translation_variable:
                    translation_variable[metadata_key] = source_entry[variable_key][metadata_key]

        # The plural variable name should never be translated as it is structural
        # Needed until we implement a CI check on the Translate PRs before merging
        translation_format = translation_entry[format_key]
        variables = set(re.findall(r'%#@([^@]+)@', translation_format)) if isinstance(translation_format, str) else set()
        if variables != {variable_key}:
            print(f"warning: {translation_filepath}: replacing invalid {format_key} in '{entry_key}': {translation_format!r}")
            translation_entry[format_key] = source_entry[format_key]

def update_stringsdict(source_filepath, translation_filepath):
    with open(source_filepath, 'rb') as f:
        source = plistlib.load(f)
    with open(translation_filepath, 'rb') as f:
        translation = plistlib.load(f)
    merge_stringsdict(source, translation, translation_filepath)
    with open(translation_filepath, 'wb') as f:
        plistlib.dump(translation, f, sort_keys=False)

def placeholders(text):
    text = URL.sub(lambda url: re.sub(r'%[0-9A-Fa-f]{2}', '', url[0]), text).replace('%%', '')
    return sorted((int(position or index), kind) for index, (position, kind) in enumerate(PLACEHOLDER.findall(text), 1))

def check_strings(source, filepath):
    errors = []
    seen = {}
    try:
        for line_number, token in parse_strings(filepath):
            value = token['value']
            if value is None:
                continue
            key = token['quoted_key'] or token['unquoted_key']
            if key in seen:
                errors.append(f"{filepath}:{line_number}: duplicate key '{key}', first used on line {seen[key]}")
            seen.setdefault(key, line_number)
            if key in source and placeholders(value) != placeholders(source[key]):
                errors.append(f"{filepath}:{line_number}: placeholders in '{key}' don't match English: {value!r}, expected {source[key]!r}")
    except ValueError as error:
        errors.append(str(error))
    return errors

def check_stringsdict(source, filepath):
    format_key = 'NSStringLocalizedFormatKey'
    variable_key = 'nevertranslate'
    type_key = 'NSStringFormatValueTypeKey'
    errors = []
    try:
        for dictionary in ElementTree.parse(filepath).iter('dict'):
            keys = [element.text for element in dictionary if element.tag == 'key']
            for key in sorted({key for key in keys if keys.count(key) > 1}):
                errors.append(f"{filepath}: duplicate key '{key}'")
        with open(filepath, 'rb') as f:
            translation = plistlib.load(f)
    except (ElementTree.ParseError, ExpatError, ValueError) as error:
        return errors + [f'{filepath}: invalid plist: {error}']

    for entry_key, entry in translation.items():
        if entry_key not in source:
            continue
        if not isinstance(entry, dict):
            errors.append(f"{filepath}: '{entry_key}' is not a dictionary")
            continue
        if entry.get(format_key, source[entry_key][format_key]) != source[entry_key][format_key]:
            errors.append(f"{filepath}: {format_key} in '{entry_key}' is {entry[format_key]!r}, expected {source[entry_key][format_key]!r}")
        for key in entry:
            if key not in (format_key, variable_key):
                errors.append(f"{filepath}: unexpected key '{key}' in '{entry_key}'")
        variable = entry.get(variable_key, {})
        if not isinstance(variable, dict):
            errors.append(f"{filepath}: '{variable_key}' in '{entry_key}' is not a dictionary")
            continue
        value_type = source[entry_key][variable_key][type_key]
        if variable.get(type_key, value_type) != value_type:
            errors.append(f"{filepath}: {type_key} in '{entry_key}' is {variable[type_key]!r}, expected {value_type!r}")
        for plural_form, value in variable.items():
            if plural_form.startswith('NSString'):
                continue
            if not isinstance(value, str) or placeholders(value) not in ([], [(1, value_type)]):
                errors.append(f"{filepath}: wrong placeholder in '{entry_key}' ({plural_form}): {value!r}, expected '%{value_type}'")
    return errors

def translation_values(filepath):
    if not os.path.exists(filepath):
        return {}
    if filepath.endswith('.strings'):
        with open(filepath, 'r', encoding='utf-8-sig') as f:
            return dict(STRINGS_LINE.findall(f.read()))
    with open(filepath, 'rb') as f:
        entries = plistlib.load(f)
    return {
        f'{entry_key} ({plural_form})': value
        for entry_key, entry in entries.items() if isinstance(entry, dict)
        for variable in [entry.get('nevertranslate')] if isinstance(variable, dict)
        for plural_form, value in variable.items() if not plural_form.startswith('NSString')
    }

def lost_translations(filepath, before, source_keys=None):
    after = translation_values(filepath)
    return [
        f"{os.path.relpath(filepath)}: translation of '{key}' changed from {value!r} to {after.get(key)!r}"
        for key, value in before.items()
        if (source_keys is None or key in source_keys) and after.get(key) != value
    ]

def check(base_directory):
    english_directory = os.path.join(base_directory, 'en.lproj')
    errors = []
    for file in sorted(os.listdir(english_directory)):
        english_filepath = os.path.join(english_directory, file)
        if file.endswith('.strings'):
            check_file = check_strings
        elif file.endswith('.stringsdict'):
            check_file = check_stringsdict
        else:
            continue
        try:
            if check_file is check_strings:
                source = read(english_filepath)
            else:
                with open(english_filepath, 'rb') as f:
                    source = plistlib.load(f)
        except (ExpatError, ValueError):
            source = {}
        for language_directory in sorted(os.listdir(base_directory)):
            filepath = os.path.join(base_directory, language_directory, file)
            if os.path.exists(filepath):
                errors += check_file(source, filepath)
    return errors

def main():
    parser = argparse.ArgumentParser(description='Fill in missing iOS translations from English.')
    parser.add_argument('--check', action='store_true', help='validate the translations without changing any files')
    args = parser.parse_args()
    base_directory = os.path.abspath(os.path.join(os.path.realpath(__file__), "..", "..", "..", "iphone",  "Maps", "LocalizedStrings"))
    if args.check:
        errors = check(os.path.relpath(base_directory))
        for error in errors:
            print(f'error: {error}')
        if errors:
            sys.exit(1)
        print('All iOS translations are valid')
        return

    language_directories = [i[1] for i in os.walk(base_directory)][0]
    language_directories.remove("en.lproj")
    translatable_files = []
    stringsdict_files = []
    for file in [i[2] for i in os.walk(os.path.join(base_directory, "en.lproj"))][0]:
        if file.endswith(".strings"):
            translatable_files.append(file)
        elif file.endswith(".stringsdict"):
            stringsdict_files.append(file)
    
    errors = []
    for translatable_file in translatable_files:
        english_filepath = os.path.join(base_directory, "en.lproj", translatable_file)
        source_keys = translation_values(english_filepath).keys()
        english_translations = read(english_filepath)
        write(english_filepath, english_translations)
        for language_directory in language_directories:
            filepath = os.path.join(base_directory, language_directory, translatable_file)
            before = translation_values(filepath)
            if not os.path.exists(filepath):
                translations = english_translations
            else:
                translations = {}
                existing_translations = read(filepath)
                for key, value in english_translations.items():
                    if not key in existing_translations:
                        translations[key] = value
                    else:
                        translations[key] = existing_translations[key]
            write(filepath, translations)
            errors += lost_translations(filepath, before, source_keys)

    for stringsdict_file in stringsdict_files:
        english_filepath = os.path.join(base_directory, "en.lproj", stringsdict_file)
        for language_directory in language_directories:
            filepath = os.path.join(base_directory, language_directory, stringsdict_file)
            if os.path.exists(filepath):
                before = translation_values(filepath)
                update_stringsdict(english_filepath, filepath)
                errors += lost_translations(filepath, before)

    for error in errors:
        print(f'error: {error}')
    if errors:
        sys.exit(1)

if __name__ == '__main__':
    main()