// Tencent is pleased to support the open source community by making RapidJSON available.
//
// Copyright (C) 2015 THL A29 Limited, a Tencent company, and Milo Yip.
//
// Licensed under the MIT License (the "License"); you may not use this file except
// in compliance with the License. You may obtain a copy of the License at
//
// http://opensource.org/licenses/MIT
//
// Unless required by applicable law or agreed to in writing, software distributed
// under the License is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
// CONDITIONS OF ANY KIND, either express or implied. See the License for the
// specific language governing permissions and limitations under the License.

// Tests of kParseNumberTextFlag: the DoubleWithText event and GenericValue::GetNumberText().

#include "unittest.h"
#include "rapidjson/document.h"
#include "rapidjson/reader.h"
#include "rapidjson/writer.h"
#include "rapidjson/stringbuffer.h"
#include <string>
#include <vector>
#include <cstdlib>

#ifdef __clang__
RAPIDJSON_DIAG_PUSH
RAPIDJSON_DIAG_OFF(c++98-compat)
RAPIDJSON_DIAG_OFF(missing-variable-declarations)
#endif

using namespace rapidjson;

namespace {

// Records the number events as "<kind>:<text>" (or "<kind>:-" for an event without a text).
struct NumberEventHandler : BaseReaderHandler<UTF8<>, NumberEventHandler> {
    NumberEventHandler() : events(), doubles() {}

    bool Int(int) { events.push_back("int:-"); return true; }
    bool Uint(unsigned) { events.push_back("uint:-"); return true; }
    bool Int64(int64_t) { events.push_back("int64:-"); return true; }
    bool Uint64(uint64_t) { events.push_back("uint64:-"); return true; }
    bool Double(double d) { events.push_back("double:-"); doubles.push_back(d); return true; }
    bool DoubleWithText(double d, const char* str, SizeType length, bool copy) {
        EXPECT_TRUE(copy);
        events.push_back("text:" + std::string(str, length));
        doubles.push_back(d);
        return true;
    }
    bool RawNumber(const char* str, SizeType length, bool) { events.push_back("raw:" + std::string(str, length)); return true; }

    std::vector<std::string> events;
    std::vector<double> doubles;
};

// Overrides only Double: BaseReaderHandler turns DoubleWithText into Double.
struct DoubleOnlyHandler : BaseReaderHandler<UTF8<>, DoubleOnlyHandler> {
    DoubleOnlyHandler() : count(0) {}
    bool Double(double) { ++count; return true; }
    int count;
};

const char* const kNumbers =
    "[1.5, -0.25, 0.0, -0.0, 1e5, 1E-5, -2.5e+3, 0.123456789012345678901234, 1577836800.123456789,"
    " 123456789012345678901234567890, -123456789012345678901234567890, 18446744073709551616,"
    " 1e-10, -2.5E-308, 0.1e-2147483649, 999599281.18169068e10,"
    " 12, -7, 4294967296, -2147483649, 18446744073709551615, -9223372036854775808]";

const char* const kExpectedEvents[] = {
    "text:1.5", "text:-0.25", "text:0.0", "text:-0.0", "text:1e5", "text:1E-5", "text:-2.5e+3",
    "text:0.123456789012345678901234", "text:1577836800.123456789",
    "text:123456789012345678901234567890", "text:-123456789012345678901234567890", "text:18446744073709551616",
    "text:1e-10", "text:-2.5E-308", "text:0.1e-2147483649", "text:999599281.18169068e10",
    "uint:-", "int:-", "uint64:-", "int64:-", "uint64:-", "int64:-"
};

template <unsigned parseFlags>
void CheckNumberEvents() {
    const size_t count = sizeof(kExpectedEvents) / sizeof(kExpectedEvents[0]);

    NumberEventHandler h;
    Reader reader;
    StringStream s(kNumbers);
    EXPECT_TRUE(reader.Parse<parseFlags | kParseNumberTextFlag>(s, h));
    ASSERT_EQ(count, h.events.size());
    for (size_t i = 0; i < count; ++i)
        EXPECT_EQ(std::string(kExpectedEvents[i]), h.events[i]);

    // The doubles are the ones parsed without the flag, bit for bit.
    NumberEventHandler without;
    Reader reader2;
    StringStream s2(kNumbers);
    EXPECT_TRUE(reader2.Parse<parseFlags>(s2, without));
    ASSERT_EQ(h.doubles.size(), without.doubles.size());
    for (size_t i = 0; i < h.doubles.size(); ++i)
        EXPECT_EQ(0, std::memcmp(&h.doubles[i], &without.doubles[i], sizeof(double)));
}

std::string Serialize(const Value& v) {
    StringBuffer buffer;
    Writer<StringBuffer> writer(buffer);
    v.Accept(writer);
    return buffer.GetString();
}

} // namespace

TEST(NumberText, ReaderEvents) {
    CheckNumberEvents<kParseNoFlags>();
    CheckNumberEvents<kParseFullPrecisionFlag>();
    CheckNumberEvents<kParseIterativeFlag>();
    CheckNumberEvents<kParseIterativeFlag | kParseFullPrecisionFlag>();
    CheckNumberEvents<kParseValidateEncodingFlag | kParseCommentsFlag | kParseTrailingCommasFlag>();
}

TEST(NumberText, ReaderInsitu) {
    char* json = StrDup(kNumbers);
    NumberEventHandler h;
    Reader reader;
    InsituStringStream s(json);
    EXPECT_TRUE(reader.Parse<kParseInsituFlag | kParseNumberTextFlag>(s, h));
    ASSERT_EQ(sizeof(kExpectedEvents) / sizeof(kExpectedEvents[0]), h.events.size());
    EXPECT_EQ(std::string("text:1577836800.123456789"), h.events[8]);
    free(json);
}

TEST(NumberText, ReaderNumbersAsStringsWins) {
    NumberEventHandler h;
    Reader reader;
    StringStream s("[1.5, 2]");
    EXPECT_TRUE(reader.Parse<kParseNumbersAsStringsFlag | kParseNumberTextFlag>(s, h));
    ASSERT_EQ(2u, h.events.size());
    EXPECT_EQ(std::string("raw:1.5"), h.events[0]);
    EXPECT_EQ(std::string("raw:2"), h.events[1]);
}

TEST(NumberText, ReaderNanAndInfHaveNoText) {
    NumberEventHandler h;
    Reader reader;
    StringStream s("[NaN, -Infinity, Inf, 2.5]");
    EXPECT_TRUE(reader.Parse<kParseNanAndInfFlag | kParseNumberTextFlag>(s, h));
    ASSERT_EQ(4u, h.events.size());
    EXPECT_EQ(std::string("double:-"), h.events[0]);
    EXPECT_EQ(std::string("double:-"), h.events[1]);
    EXPECT_EQ(std::string("double:-"), h.events[2]);
    EXPECT_EQ(std::string("text:2.5"), h.events[3]);
}

TEST(NumberText, ReaderBaseHandlerForwardsToDouble) {
    DoubleOnlyHandler h;
    Reader reader;
    StringStream s("[1.5, 2, 3e1]");
    EXPECT_TRUE(reader.Parse<kParseNumberTextFlag>(s, h));
    EXPECT_EQ(2, h.count);
}

TEST(NumberText, ReaderAfterError) {
    Reader reader;
    {
        NumberEventHandler h;
        StringStream s("[1.25e]");
        EXPECT_FALSE(reader.Parse<kParseNumberTextFlag>(s, h));
        EXPECT_EQ(kParseErrorNumberMissExponent, reader.GetParseErrorCode());
    }
    {
        NumberEventHandler h;
        StringStream s("[1.]");
        EXPECT_FALSE(reader.Parse<kParseNumberTextFlag>(s, h));
        EXPECT_EQ(kParseErrorNumberMissFraction, reader.GetParseErrorCode());
    }
    {
        // IterativeParseNext does not clear the reader's stacks after an error.
        NumberEventHandler h;
        StringStream s("[3.75e+");
        reader.IterativeParseInit();
        while (!reader.IterativeParseComplete())
            if (!reader.IterativeParseNext<kParseNumberTextFlag>(s, h))
                break;
        EXPECT_TRUE(reader.HasParseError());
    }
    NumberEventHandler h;
    StringStream s("[2.5, 1e2]");
    EXPECT_TRUE(reader.Parse<kParseNumberTextFlag>(s, h));
    ASSERT_EQ(2u, h.events.size());
    EXPECT_EQ(std::string("text:2.5"), h.events[0]);
    EXPECT_EQ(std::string("text:1e2"), h.events[1]);
}

TEST(NumberText, ReaderLongNumbers) {
    std::string fraction = "0.";
    for (int i = 0; i < 5000; ++i)
        fraction += static_cast<char>('0' + i % 10);
    std::string integer(300, '9');
    const std::string json = "[" + fraction + "," + integer + "]";

    NumberEventHandler h;
    Reader reader(0, 16);
    StringStream s(json.c_str());
    EXPECT_TRUE(reader.Parse<kParseNumberTextFlag | kParseFullPrecisionFlag>(s, h));
    ASSERT_EQ(2u, h.events.size());
    EXPECT_EQ("text:" + fraction, h.events[0]);
    EXPECT_EQ("text:" + integer, h.events[1]);
}

TEST(NumberText, Document) {
    // Full precision gives the same doubles whatever the compiler contracts.
    Document doc;
    doc.Parse<kParseNumberTextFlag | kParseFullPrecisionFlag>("{\"x\":1577836800.123456789,\"i\":12,\"big\":123456789012345678901234567890,\"a\":[0.12345678901234567890,-1e-7]}");
    ASSERT_FALSE(doc.HasParseError());

    const Value& x = doc["x"];
    EXPECT_TRUE(x.IsDouble());
    EXPECT_TRUE(x.IsNumber());
    EXPECT_EQ(kNumberType, x.GetType());
    EXPECT_TRUE(x.HasNumberText());
    EXPECT_STREQ("1577836800.123456789", x.GetNumberText());
    EXPECT_EQ(20u, x.GetNumberTextLength());
    EXPECT_DOUBLE_EQ(1577836800.123456789, x.GetDouble());

    EXPECT_FALSE(doc["i"].HasNumberText());
    EXPECT_TRUE(doc["i"].GetNumberText() == 0);
    EXPECT_EQ(0u, doc["i"].GetNumberTextLength());
    EXPECT_STREQ("123456789012345678901234567890", doc["big"].GetNumberText());
    EXPECT_STREQ("0.12345678901234567890", doc["a"][0].GetNumberText());
    EXPECT_STREQ("-1e-7", doc["a"][1].GetNumberText());
    EXPECT_FALSE(doc["a"].HasNumberText());

    // Values, comparison and output do not change.
    Document plain;
    plain.Parse<kParseFullPrecisionFlag>("{\"x\":1577836800.123456789,\"i\":12,\"big\":123456789012345678901234567890,\"a\":[0.12345678901234567890,-1e-7]}");
    ASSERT_FALSE(plain.HasParseError());
    EXPECT_FALSE(plain["x"].HasNumberText());
    EXPECT_TRUE(plain["x"].GetNumberText() == 0);
    EXPECT_TRUE(doc == plain);
    EXPECT_TRUE(doc["x"] == plain["x"]);
    EXPECT_EQ(Serialize(plain), Serialize(doc));
}

TEST(NumberText, DocumentRootNumber) {
    Document doc;
    doc.Parse<kParseNumberTextFlag>("  -12.50e-1 ");
    ASSERT_FALSE(doc.HasParseError());
    EXPECT_STREQ("-12.50e-1", doc.GetNumberText());
    EXPECT_DOUBLE_EQ(-1.25, doc.GetDouble());

    doc.Parse<kParseNumberTextFlag | kParseIterativeFlag>("7.5");
    ASSERT_FALSE(doc.HasParseError());
    EXPECT_STREQ("7.5", doc.GetNumberText());

    doc.Parse<kParseNumberTextFlag>("7");
    ASSERT_FALSE(doc.HasParseError());
    EXPECT_FALSE(doc.HasNumberText());
}

TEST(NumberText, DocumentInsitu) {
    char* json = StrDup("[2.75, \"s\"]");
    Document doc;
    doc.ParseInsitu<kParseNumberTextFlag>(json);
    ASSERT_FALSE(doc.HasParseError());
    EXPECT_STREQ("2.75", doc[0].GetNumberText());
    // The text is a copy, not a pointer into the input.
    EXPECT_NE(static_cast<const char*>(json + 1), doc[0].GetNumberText());
    free(json);
}

TEST(NumberText, OtherValuesHaveNoText) {
    typedef GenericDocument<UTF8<>, CrtAllocator> CrtDocument;
    CrtDocument doc;
    doc.Parse<kParseNumberTextFlag>("[\"s\", \"a string too long to be stored inline\", true, false, null, [], {\"k\": 1}, 7, -7, 18446744073709551615]");
    ASSERT_FALSE(doc.HasParseError());
    for (SizeType i = 0; i < doc.Size(); ++i) {
        EXPECT_FALSE(doc[i].HasNumberText());
        EXPECT_TRUE(doc[i].GetNumberText() == 0);
        EXPECT_EQ(0u, doc[i].GetNumberTextLength());
    }
    EXPECT_FALSE(doc[6]["k"].HasNumberText());
    EXPECT_FALSE(Value(1.5).HasNumberText());
    EXPECT_FALSE(Value(1.5f).HasNumberText());
    EXPECT_FALSE(Value("short").HasNumberText());
}

TEST(NumberText, ValueConstructorAndSetters) {
    Document doc;
    Value v(0.5, "0.50", 4, doc.GetAllocator());
    EXPECT_TRUE(v.IsDouble());
    EXPECT_STREQ("0.50", v.GetNumberText());
    EXPECT_EQ(4u, v.GetNumberTextLength());
    EXPECT_DOUBLE_EQ(0.5, v.GetDouble());

    Value empty(1.0, "", 0, doc.GetAllocator());
    EXPECT_TRUE(empty.HasNumberText());
    EXPECT_STREQ("", empty.GetNumberText());

    Value moved;
    moved = v;  // Move.
    EXPECT_TRUE(v.IsNull());
    EXPECT_STREQ("0.50", moved.GetNumberText());

    Value other(1);
    other.Swap(moved);
    EXPECT_STREQ("0.50", other.GetNumberText());
    EXPECT_TRUE(moved.IsInt());

    other.SetDouble(2.0);
    EXPECT_FALSE(other.HasNumberText());
    EXPECT_DOUBLE_EQ(2.0, other.GetDouble());
}

// CrtAllocator frees each block: run under ASan/LSan to check the text is freed exactly once.
TEST(NumberText, CrtAllocator) {
    typedef GenericDocument<UTF8<>, CrtAllocator> CrtDocument;
    typedef GenericValue<UTF8<>, CrtAllocator> CrtValue;
    CrtDocument doc;
    doc.Parse<kParseNumberTextFlag>("{\"a\":[1.5,2.25,{\"b\":3.125}],\"c\":4.0625}");
    ASSERT_FALSE(doc.HasParseError());
    EXPECT_STREQ("2.25", doc["a"][1].GetNumberText());

    doc["a"][0].SetInt(1);
    doc["c"].SetString("s", doc.GetAllocator());
    doc["a"][2]["b"] = CrtValue(9.5, "9.50", 4, doc.GetAllocator());
    EXPECT_STREQ("9.50", doc["a"][2]["b"].GetNumberText());

    CrtDocument copy;
    copy.CopyFrom(doc, copy.GetAllocator());
    EXPECT_STREQ("9.50", copy["a"][2]["b"].GetNumberText());
    EXPECT_DOUBLE_EQ(9.5, copy["a"][2]["b"].GetDouble());
    EXPECT_STREQ("2.25", copy["a"][1].GetNumberText());
    EXPECT_DOUBLE_EQ(2.25, copy["a"][1].GetDouble());
    EXPECT_NE(doc["a"][2]["b"].GetNumberText(), copy["a"][2]["b"].GetNumberText());
}

TEST(NumberText, DeepCopyToAnotherAllocator) {
    Value copy;
    Document target;
    {
        Document source;
        source.Parse<kParseNumberTextFlag>("[1.000000000000000000001, 2]");
        ASSERT_FALSE(source.HasParseError());
        copy.CopyFrom(source, target.GetAllocator());
        EXPECT_NE(source[0].GetNumberText(), copy[0].GetNumberText());
    }
    // The source and its allocator are gone.
    EXPECT_STREQ("1.000000000000000000001", copy[0].GetNumberText());
    EXPECT_TRUE(copy[0].IsDouble());
    EXPECT_DOUBLE_EQ(1.0, copy[0].GetDouble());
    EXPECT_EQ(23u, copy[0].GetNumberTextLength());
    EXPECT_FALSE(copy[1].HasNumberText());
}

TEST(NumberText, WideCharacters) {
    GenericDocument<UTF16<> > doc;
    doc.Parse<kParseNumberTextFlag>(L"[3.5, -1e-3]");
    ASSERT_FALSE(doc.HasParseError());
    EXPECT_EQ(std::wstring(L"3.5"), std::wstring(doc[0].GetNumberText()));
    EXPECT_EQ(5u, doc[1].GetNumberTextLength());

    // UTF-8 input into a UTF-16 document.
    GenericDocument<UTF16<> > transcoded;
    StringStream s("[0.1250]");
    transcoded.ParseStream<kParseNumberTextFlag, UTF8<> >(s);
    ASSERT_FALSE(transcoded.HasParseError());
    EXPECT_EQ(std::wstring(L"0.1250"), std::wstring(transcoded[0].GetNumberText()));
}

#ifdef __clang__
RAPIDJSON_DIAG_POP
#endif
