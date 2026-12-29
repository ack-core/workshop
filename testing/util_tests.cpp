
#include "runner.h"

namespace {
    int g_tmp_call_counter = 0;

    class CallbackTarget {
    public:
        int add(int v) {
            _sum += v;
            return _sum;
        }

    private:
        int _sum = 0;
    };

    class SignalTarget {
    public:
        void add(int a, int b) {
            sum += a + b;
            calls++;
        }

        int sum = 0;
        int calls = 0;
    };

    class DerivedSignalTarget : public SignalTarget {};

    std::string narrow(const std::uint16_t *p, std::size_t len) {
        std::string result;
        for (std::size_t i = 0; i < len; i++) {
            result.push_back(char(p[i]));
        }
        return result;
    }
}

namespace test {
    bool util_callback_test(const API &api) {
        // empty
        util::callback<int(int)> empty;
        EXPECT_FALSE(empty);
        EXPECT_EQ(empty(5), 0);

        // stateless lambda
        g_tmp_call_counter = 0;
        util::callback<void()> cb0 = []() {
            g_tmp_call_counter++;
        };
        EXPECT_TRUE(cb0);
        cb0();
        cb0();
        EXPECT_EQ(g_tmp_call_counter, 2);

        // captured fields are saved by value
        int base = 10;
        const std::string text = "abc";
        util::callback<int(int)> cb1 = [base, text](int v) {
            return base + v + int(text.length());
        };
        base = 100;
        EXPECT_EQ(cb1(5), 18);

        // mutable lambda keeps its state between calls
        util::callback<int()> cb2 = [n = 0]() mutable {
            return ++n;
        };
        EXPECT_EQ(cb2(), 1);
        EXPECT_EQ(cb2(), 2);
        EXPECT_EQ(cb2(), 3);

        // captured objects are released with callback
        auto token = std::make_shared<int>(7);
        {
            util::callback<int()> cb3 = [token]() {
                return *token;
            };
            EXPECT_EQ(token.use_count(), 2);
            EXPECT_EQ(cb3(), 7);
        }
        EXPECT_EQ(token.use_count(), 1);

        // move ctor and move assignment
        util::callback<int(int)> cb4 = [](int v) {
            return v * 2;
        };
        util::callback<int(int)> cb5 (std::move(cb4));
        EXPECT_FALSE(cb4);
        EXPECT_TRUE(cb5);
        EXPECT_EQ(cb5(4), 8);

        util::callback<int(int)> cb6 = [](int v) {
            return v * 3;
        };
        cb6 = std::move(cb5);
        EXPECT_FALSE(cb5);
        EXPECT_EQ(cb6(4), 8);

        // call and reset
        EXPECT_EQ(cb6.callAndReset(5), 10);
        EXPECT_FALSE(cb6);
        EXPECT_EQ(cb6(5), 0);

        // weak object + method
        auto target = std::make_shared<CallbackTarget>();
        util::callback<int(int)> cb7 (std::weak_ptr<CallbackTarget>(target), &CallbackTarget::add);
        EXPECT_EQ(cb7(2), 2);
        EXPECT_EQ(cb7(3), 5);
        target = nullptr;
        EXPECT_TRUE(cb7);
        EXPECT_EQ(cb7(3), 0);

        return true;
    }

    bool util_callback_arguments_test(const API &api) {
        // reference args modify caller's variables
        util::callback<void(std::string &, int &)> cb0 = [](std::string &s, int &n) {
            s += "x";
            n++;
        };
        std::string text = "a";
        int number = 1;
        cb0(text, number);
        EXPECT_EQ(text, "ax");
        EXPECT_EQ(number, 2);

        // move-only by-value arg is owned by lambda
        std::unique_ptr<int> kept;
        util::callback<int(std::unique_ptr<int>)> cb1 = [&kept](std::unique_ptr<int> p) {
            kept = std::move(p);
            return *kept;
        };
        auto arg = std::make_unique<int>(9);
        int *raw = arg.get();
        EXPECT_EQ(cb1(std::move(arg)), 9);
        EXPECT_FALSE(arg);
        EXPECT_EQ(kept.get(), raw);

        // move-only lambda
        util::callback<int()> cb2 = [p = std::make_unique<int>(4)]() {
            return *p;
        };
        EXPECT_EQ(cb2(), 4);

        // weak object + void method
        auto target = std::make_shared<SignalTarget>();
        util::callback<void(int, int)> cb3 (std::weak_ptr<SignalTarget>(target), &SignalTarget::add);
        cb3(1, 2);
        EXPECT_EQ(target->sum, 3);
        target = nullptr;
        EXPECT_TRUE(cb3);
        cb3(1, 2);

        // already expired weak object
        std::weak_ptr<CallbackTarget> expired = std::make_shared<CallbackTarget>();
        util::callback<int(int)> cb4 (expired, &CallbackTarget::add);
        EXPECT_TRUE(cb4);
        EXPECT_EQ(cb4(5), 0);

        return true;
    }

    bool util_callback_rearm_test(const API &api) {
        auto token = std::make_shared<int>(7);

        // move-assigning empty releases captures
        util::callback<int()> cb0 = [token]() {
            return *token;
        };
        EXPECT_EQ(token.use_count(), 2);
        cb0 = util::callback<int()>();
        EXPECT_FALSE(cb0);
        EXPECT_EQ(token.use_count(), 1);

        // callAndReset releases captures
        util::callback<int()> cb1 = [token]() {
            return *token;
        };
        EXPECT_EQ(cb1.callAndReset(), 7);
        EXPECT_EQ(token.use_count(), 1);

        // re-arm inside callAndReset
        util::callback<int()> cb2;
        cb2 = [&cb2, token]() {
            cb2 = []() {
                return 2;
            };
            return 1;
        };
        EXPECT_EQ(token.use_count(), 2);
        EXPECT_EQ(cb2.callAndReset(), 1);
        EXPECT_EQ(token.use_count(), 1);
        EXPECT_TRUE(cb2);
        EXPECT_EQ(cb2(), 2);

        return true;
    }

    bool util_signal_test(const API &api) {
        // notify without subscribers
        util::signal<void(int, int)> empty;
        empty.notify(1, 2);

        auto t0 = std::make_shared<SignalTarget>();
        auto t1 = std::make_shared<DerivedSignalTarget>();
        auto t2 = std::make_shared<SignalTarget>();
        {
            util::signal<void(int, int)> sig;
            sig.subscribe(std::weak_ptr<SignalTarget>(t0), &SignalTarget::add);
            sig.subscribe(std::weak_ptr<DerivedSignalTarget>(t1), &SignalTarget::add);
            sig.subscribe(std::weak_ptr<SignalTarget>(t2), &SignalTarget::add);
            sig.subscribe(std::weak_ptr<SignalTarget>(t0), &SignalTarget::add);

            // signal doesn't own targets
            EXPECT_EQ(t0.use_count(), 1);
            EXPECT_EQ(t1.use_count(), 1);

            // every subscription is called, the same target twice
            sig.notify(1, 2);
            EXPECT_EQ(t0->calls, 2);
            EXPECT_EQ(t0->sum, 6);
            EXPECT_EQ(t1->calls, 1);
            EXPECT_EQ(t1->sum, 3);
            EXPECT_EQ(t2->calls, 1);

            // expired target is skipped, others are still called
            t2 = nullptr;
            sig.notify(10, 20);
            EXPECT_EQ(t0->calls, 4);
            EXPECT_EQ(t0->sum, 66);
            EXPECT_EQ(t1->calls, 2);
            EXPECT_EQ(t1->sum, 33);

            t0 = nullptr;
            t1 = nullptr;
            sig.notify(1, 1);
        }

        return true;
    }

    bool util_strstream_atoi_atof_test(const API &api) {
        std::size_t len = 0;

        // atoi
        EXPECT_EQ(util::strstream::atoi("123", len), 123);
        EXPECT_EQ(len, 3u);
        EXPECT_EQ(util::strstream::atoi("0", len), 0);
        EXPECT_EQ(len, 1u);
        EXPECT_EQ(util::strstream::atoi("-45", len), -45);
        EXPECT_EQ(len, 3u);
        EXPECT_EQ(util::strstream::atoi("+45", len), 45);
        EXPECT_EQ(len, 3u);
        EXPECT_EQ(util::strstream::atoi("0x1F", len), 31);
        EXPECT_EQ(len, 4u);
        EXPECT_EQ(util::strstream::atoi("0xff", len), 255);
        EXPECT_EQ(len, 4u);
        EXPECT_EQ(util::strstream::atoi("-0x10", len), -16);
        EXPECT_EQ(len, 5u);
        EXPECT_EQ(util::strstream::atoi("9000000000", len), 9000000000ll);
        EXPECT_EQ(len, 10u);
        EXPECT_EQ(util::strstream::atoi("42abc", len), 42);
        EXPECT_EQ(len, 2u);
        EXPECT_EQ(util::strstream::atoi("12 34", len), 12);
        EXPECT_EQ(len, 2u);
        EXPECT_EQ(util::strstream::atoi("abc", len), 0);
        EXPECT_EQ(len, 0u);
        EXPECT_EQ(util::strstream::atoi("", len), 0);
        EXPECT_EQ(len, 0u);
        EXPECT_EQ(util::strstream::atoi("+", len), 0);
        EXPECT_EQ(len, 0u);
        EXPECT_EQ(util::strstream::atoi("-", len), 0);
        EXPECT_EQ(len, 0u);
        EXPECT_EQ(util::strstream::atoi("+x", len), 0);
        EXPECT_EQ(len, 0u);
        EXPECT_EQ(util::strstream::atoi("0x", len), 0);
        EXPECT_EQ(len, 0u);
        EXPECT_EQ(util::strstream::atoi("-0x", len), 0);
        EXPECT_EQ(len, 0u);
        EXPECT_EQ(util::strstream::atoi("0xg", len), 0);
        EXPECT_EQ(len, 0u);

        // atof
        EXPECT_EQ_F(util::strstream::atof("1.5", len), 1.5f);
        EXPECT_EQ(len, 3u);
        EXPECT_EQ_F(util::strstream::atof("42", len), 42.0f);
        EXPECT_EQ(len, 2u);
        EXPECT_EQ_F(util::strstream::atof("-0.25", len), -0.25f);
        EXPECT_EQ(len, 5u);
        EXPECT_EQ_F(util::strstream::atof("+3.75", len), 3.75f);
        EXPECT_EQ(len, 5u);
        EXPECT_EQ_F(util::strstream::atof(".5", len), 0.5f);
        EXPECT_EQ(len, 2u);
        EXPECT_EQ_F(util::strstream::atof("7.", len), 7.0f);
        EXPECT_EQ(len, 2u);
        EXPECT_EQ_F(util::strstream::atof("3.14159", len), 3.14159f);
        EXPECT_EQ(len, 7u);
        EXPECT_EQ_F(util::strstream::atof("2.5x", len), 2.5f);
        EXPECT_EQ(len, 3u);
        EXPECT_EQ_F(util::strstream::atof("1.25 2", len), 1.25f);
        EXPECT_EQ(len, 4u);
        EXPECT_LT(util::strstream::atof("0.1", len), util::strstream::atof("0.2", len));
        EXPECT_LT(util::strstream::atof("-1", len), util::strstream::atof("1", len));
        EXPECT_EQ_F(util::strstream::atof("abc", len), 0.0f);
        EXPECT_EQ(len, 0u);
        EXPECT_EQ_F(util::strstream::atof("", len), 0.0f);
        EXPECT_EQ(len, 0u);
        EXPECT_EQ_F(util::strstream::atof("+", len), 0.0f);
        EXPECT_EQ(len, 0u);
        EXPECT_EQ_F(util::strstream::atof("-", len), 0.0f);
        EXPECT_EQ(len, 0u);
        EXPECT_EQ_F(util::strstream::atof(".", len), 0.0f);
        EXPECT_EQ(len, 0u);
        EXPECT_EQ_F(util::strstream::atof("-.", len), 0.0f);
        EXPECT_EQ(len, 0u);
        EXPECT_EQ_F(util::strstream::atof("+.x", len), 0.0f);
        EXPECT_EQ(len, 0u);

        return true;
    }

    bool util_strstream_char_reading_test(const API &api) {
        // '#' is outside of the stream and must stay invisible
        const char *text = " \t\n ab c#";
        util::strstream stream (text, 8);
        EXPECT_FALSE(stream.isEof());

        // skipws stops at first printable char
        stream.skipws();
        EXPECT_EQ(stream.current(), text + 4);

        // peekChar doesn't advance, getChar does
        EXPECT_EQ(stream.peekChar(), 'a');
        EXPECT_EQ(stream.peekChar(), 'a');
        EXPECT_EQ(stream.current(), text + 4);
        EXPECT_EQ(stream.getChar(), 'a');
        EXPECT_EQ(stream.current(), text + 5);
        EXPECT_EQ(stream.getChar(), 'b');

        stream.skipws();
        EXPECT_EQ(stream.current(), text + 7);
        stream.skipws();
        EXPECT_EQ(stream.current(), text + 7);
        EXPECT_FALSE(stream.isEof());
        EXPECT_EQ(stream.getChar(), 'c');

        // end of stream
        EXPECT_TRUE(stream.isEof());
        EXPECT_TRUE(stream);
        EXPECT_EQ(stream.peekChar(), 0);
        EXPECT_EQ(stream.getChar(), 0);
        EXPECT_EQ(stream.current(), text + 8);

        // skipws stops at the end of stream
        const char *blank = "  #";
        util::strstream spaces (blank, 2);
        spaces.skipws();
        EXPECT_EQ(spaces.current(), blank + 2);
        EXPECT_TRUE(spaces.isEof());

        // empty stream
        util::strstream empty ("", 0);
        EXPECT_TRUE(empty.isEof());
        EXPECT_TRUE(empty);
        EXPECT_EQ(empty.getChar(), 0);

        // error state is independent of position and stays until the end
        util::strstream errors ("ab", 2);
        EXPECT_TRUE(errors);
        EXPECT_FALSE(errors.isError());
        errors.setError();
        EXPECT_TRUE(errors.isError());
        EXPECT_FALSE(errors);
        EXPECT_EQ(errors.getChar(), 'a');
        EXPECT_FALSE(errors.isEof());
        EXPECT_TRUE(errors.isError());
        EXPECT_FALSE(errors);

        return true;
    }

    bool util_strstream_extraction_test(const API &api) {
        // integers of different types separated by any whitespace
        int negative = 0, hex = 0;
        std::int64_t large = 0;
        std::uint8_t byte = 0;
        util::strstream integers ("-12\t0x1F\n 9000000000 200", 24);
        EXPECT_TRUE(integers >> negative >> hex >> large >> byte);
        EXPECT_EQ(negative, -12);
        EXPECT_EQ(hex, 31);
        EXPECT_EQ(large, 9000000000ll);
        EXPECT_EQ(byte, 200);
        EXPECT_TRUE(integers.isEof());

        // floats
        float f0 = 0.0f, f1 = 0.0f;
        double d = 0.0;
        util::strstream floats ("1.5 -0.25 7", 11);
        EXPECT_TRUE(floats >> f0 >> d >> f1);
        EXPECT_EQ_F(f0, 1.5f);
        EXPECT_EQ_F(d, -0.25f);
        EXPECT_EQ_F(f1, 7.0f);
        EXPECT_TRUE(floats.isEof());

        // strings are split by whitespace only and replace the previous value
        std::string s0 = "old", s1;
        util::strstream strings ("  foo,bar\tbaz", 13);
        EXPECT_TRUE(strings >> s0 >> s1);
        EXPECT_EQ(s0, "foo,bar");
        EXPECT_EQ(s1, "baz");

        // different types in a row, number ends at the first non-number char
        int i = 0;
        std::string s2;
        float f2 = 0.0f;
        util::strstream mixed ("12abc 2.5", 9);
        EXPECT_TRUE(mixed >> i >> s2 >> f2);
        EXPECT_EQ(i, 12);
        EXPECT_EQ(s2, "abc");
        EXPECT_EQ_F(f2, 2.5f);

        return true;
    }

    bool util_strstream_extraction_errors_test(const API &api) {
        int i = 7;
        float f = 7.0f;
        std::string s = "old";

        // bad input sets error, keeps the value and doesn't advance
        const char *bad = "  abc";
        util::strstream badInt (bad, 5);
        EXPECT_FALSE(badInt >> i);
        EXPECT_TRUE(badInt.isError());
        EXPECT_EQ(i, 7);
        EXPECT_EQ(badInt.current(), bad + 2);

        util::strstream badFloat (bad, 5);
        EXPECT_FALSE(badFloat >> f);
        EXPECT_EQ_F(f, 7.0f);
        EXPECT_EQ(badFloat.current(), bad + 2);

        // no string in stream
        util::strstream blank ("   ", 3);
        EXPECT_FALSE(blank >> s);
        EXPECT_EQ(s, "");

        // error stays in a chain, the rest of values are not touched
        int a = 0, b = 5, c = 5;
        util::strstream chain ("1 x 3", 5);
        EXPECT_FALSE(chain >> a >> b >> c);
        EXPECT_EQ(a, 1);
        EXPECT_EQ(b, 5);
        EXPECT_EQ(c, 5);

        // chars outside of the stream must stay invisible
        util::strstream limitedInt ("12345", 2);
        EXPECT_TRUE(limitedInt >> i);
        EXPECT_EQ(i, 12);
        EXPECT_TRUE(limitedInt.isEof());
        EXPECT_FALSE(limitedInt >> i);
        EXPECT_EQ(i, 12);

        util::strstream limitedFloat ("1.5678 9", 3);
        EXPECT_TRUE(limitedFloat >> f);
        EXPECT_EQ_F(f, 1.5f);
        EXPECT_TRUE(limitedFloat.isEof());

        util::strstream limitedString ("abcd", 2);
        EXPECT_TRUE(limitedString >> s);
        EXPECT_EQ(s, "ab");

        return true;
    }

    bool util_strstream_helpers_test(const API &api) {
        // shader-like signature
        std::string name, args, type;
        util::strstream signature ("  calc0(a(b) c)->float {", 24);
        EXPECT_TRUE(signature >> util::word(name) >> util::braced(args, '(', ')') >> util::sequence("->") >> type >> util::sequence("{"));
        EXPECT_EQ(name, "calc0");
        EXPECT_EQ(args, "a(b) c");
        EXPECT_EQ(type, "float");
        EXPECT_TRUE(signature.isEof());

        // nested braces and same opening/closing chars
        std::string nested, quoted;
        util::strstream braces (" {a{b{c}}d} \"x y\"", 17);
        EXPECT_TRUE(braces >> util::braced(nested, '{', '}') >> util::braced(quoted, '"', '"'));
        EXPECT_EQ(nested, "a{b{c}}d");
        EXPECT_EQ(quoted, "x y");

        // word stops at first non-alphanumeric char
        std::string w0, w1;
        util::strstream words ("abc12_def", 9);
        EXPECT_TRUE(words >> util::word(w0) >> util::sequence("_") >> util::word(w1));
        EXPECT_EQ(w0, "abc12");
        EXPECT_EQ(w1, "def");

        // nlist reads count then values and appends to output
        std::vector<int> ints = {9};
        std::vector<std::string> strings;
        util::strstream lists ("3 1 -2 0x10 2 aa bb", 19);
        EXPECT_TRUE(lists >> util::nlist(ints) >> util::nlist(strings));
        EXPECT_EQ(ints, std::vector<int>({9, 1, -2, 16}));
        EXPECT_EQ(strings, std::vector<std::string>({"aa", "bb"}));

        std::vector<float> empty;
        util::strstream emptyList ("0", 1);
        EXPECT_TRUE(emptyList >> util::nlist(empty));
        EXPECT_TRUE(empty.empty());

        return true;
    }

    bool util_strstream_helpers_errors_test(const API &api) {
        // sequence mismatch
        util::strstream badSequence ("-> x", 4);
        EXPECT_FALSE(badSequence >> util::sequence("=>"));
        util::strstream shortSequence ("-", 1);
        EXPECT_FALSE(shortSequence >> util::sequence("->"));

        // braced without opening or closing
        std::string out;
        util::strstream noOpening ("a}", 2);
        EXPECT_FALSE(noOpening >> util::braced(out, '{', '}'));
        util::strstream noClosing ("{a{b}", 5);
        EXPECT_FALSE(noClosing >> util::braced(out, '{', '}'));

        // braced content outside of the stream must stay invisible
        util::strstream limitedBraced ("{ab}", 3);
        EXPECT_FALSE(limitedBraced >> util::braced(out, '{', '}'));

        // word in empty stream
        std::string w;
        util::strstream blank ("   ", 3);
        EXPECT_FALSE(blank >> util::word(w));

        // nlist without count or with less values than count
        std::vector<int> ints;
        util::strstream noCount ("x 1", 3);
        EXPECT_FALSE(noCount >> util::nlist(ints));
        EXPECT_TRUE(ints.empty());
        util::strstream lessValues ("3 1 2", 5);
        EXPECT_FALSE(lessValues >> util::nlist(ints));
        EXPECT_EQ(ints, std::vector<int>({1, 2}));

        return true;
    }

    bool util_strstream_number_writing_test(const API &api) {
        char a[32];
        std::uint16_t w[32];

        // ltoa
        EXPECT_EQ(std::string(a, util::strstream::ltoa(a, 0)), "0");
        EXPECT_EQ(std::string(a, util::strstream::ltoa(a, 7)), "7");
        EXPECT_EQ(std::string(a, util::strstream::ltoa(a, -45)), "-45");
        EXPECT_EQ(std::string(a, util::strstream::ltoa(a, 9000000000ll)), "9000000000");

        // ltow
        EXPECT_EQ(narrow(w, util::strstream::ltow(w, 0)), "0");
        EXPECT_EQ(narrow(w, util::strstream::ltow(w, 1230)), "1230");
        EXPECT_EQ(narrow(w, util::strstream::ltow(w, -9000000000ll)), "-9000000000");

        // ftos rounds to precision
        EXPECT_EQ(util::strstream::ftos(0.0), "0.0000");
        EXPECT_EQ(util::strstream::ftos(1.5), "1.5000");
        EXPECT_EQ(util::strstream::ftos(-0.25), "-0.2500");
        EXPECT_EQ(util::strstream::ftos(123.45678), "123.4568");
        EXPECT_EQ(util::strstream::ftos(9.99996), "10.0000");
        EXPECT_EQ(util::strstream::ftos(2.5, 1), "2.5");
        EXPECT_EQ(util::strstream::ftos(2.6, 0), "3");

        // ftow
        EXPECT_EQ(narrow(w, util::strstream::ftow(w, 0.5)), "0.500000");
        EXPECT_EQ(narrow(w, util::strstream::ftow(w, -12.126, 2)), "-12.13");
        EXPECT_EQ(narrow(w, util::strstream::ftow(w, 7.4, 0)), "7");

        // ptow writes all hex digits of pointer
        const std::string zeros (2 * sizeof(void *) - 4, '0');
        EXPECT_EQ(narrow(w, util::strstream::ptow(w, reinterpret_cast<const void *>(0x1A2F))), zeros + "1A2F");
        EXPECT_EQ(narrow(w, util::strstream::ptow(w, nullptr)), zeros + "0000");

        // mstoa writes time prefix
        EXPECT_EQ(std::string(a, util::strstream::mstoa(a, 0)), "00:00:00.000 - ");
        EXPECT_EQ(std::string(a, util::strstream::mstoa(a, 7)), "00:00:00.007 - ");
        EXPECT_EQ(std::string(a, util::strstream::mstoa(a, 45296789)), "12:34:56.789 - ");
        EXPECT_EQ(narrow(w, util::strstream::mstoa(w, 3599999)), "00:59:59.999 - ");

        return true;
    }

    bool util_description_set_get_test(const API &api) {
        util::Description desc;
        EXPECT_TRUE(desc.setBool("b", true));
        EXPECT_TRUE(desc.setInteger("i", -5));
        EXPECT_TRUE(desc.setNumber("n", 2.5));
        EXPECT_TRUE(desc.setString("s", "abc"));
        EXPECT_TRUE(desc.setVector3f("v", math::vector3f(1.0f, 2.0f, 3.0f)));
        EXPECT_TRUE(desc.setVector3i("vi", math::vector3i(4, 5, 6)));
        EXPECT_EQ(desc.size(), 6u);

        EXPECT_EQ(*desc.getBool("b"), true);
        EXPECT_EQ(*desc.getInteger("i"), -5);
        EXPECT_EQ_F(*desc.getNumber("n"), 2.5f);
        EXPECT_EQ(*desc.getString("s"), "abc");
        EXPECT_EQ_F(desc.getVector3f("v")->z, 3.0f);
        EXPECT_EQ(desc.getVector3i("vi")->y, 5);

        // missing name or another type
        EXPECT_EQ(desc.getInteger("missing"), nullptr);
        EXPECT_EQ(desc.getInteger("n"), nullptr);
        EXPECT_EQ(desc.getVector3i("v"), nullptr);
        EXPECT_EQ(desc.getDescription("s"), nullptr);

        // type mismatch doesn't change anything
        EXPECT_FALSE(desc.setString("i", "x"));
        EXPECT_FALSE(desc.setNumber("i", 1.0, false));
        EXPECT_EQ(desc.setDescription("i"), nullptr);
        EXPECT_EQ(*desc.getInteger("i"), -5);
        EXPECT_EQ(desc.size(), 6u);

        // replace overwrites, no replace adds one more value
        EXPECT_TRUE(desc.setInteger("i", 7));
        EXPECT_EQ(desc.size(), 6u);
        EXPECT_EQ(*desc.getInteger("i"), 7);
        EXPECT_TRUE(desc.setInteger("i", 8, false));
        EXPECT_EQ(desc.size(), 7u);
        EXPECT_EQ(desc.getIntegers("i"), std::vector<std::int64_t>({7, 8}));

        // nested description is cleared only with replace
        desc.setDescription("d")->setInteger("x", 1);
        EXPECT_EQ(*desc.getDescription("d")->getInteger("x"), 1);
        EXPECT_EQ(desc.setDescription("d", false)->size(), 1u);
        EXPECT_TRUE(desc.setDescription("d")->empty());
        EXPECT_EQ(desc.size(), 8u);

        return true;
    }

    bool util_description_default_values_test(const API &api) {
        util::Description desc;
        desc.setInteger("i", 3);
        desc.setString("s", "abc");

        EXPECT_EQ(desc.getInteger("i", 9), 3);
        EXPECT_EQ(desc.getString("s", "def"), "abc");

        // missing name
        EXPECT_EQ(desc.getInteger("missing", 9), 9);
        EXPECT_EQ(desc.getBool("missing", true), true);
        EXPECT_EQ_F(desc.getNumber("missing", 1.5), 1.5f);
        EXPECT_EQ(desc.getString("missing", "def"), "def");
        EXPECT_EQ(desc.getVector2i("missing", math::vector2i(1, 2)).y, 2);

        // another type
        EXPECT_EQ(desc.getInteger("s", 9), 9);
        EXPECT_EQ(desc.getString("i", "def"), "def");
        EXPECT_EQ_F(desc.getNumber("i", 1.5), 1.5f);

        return true;
    }

    bool util_description_parse_test(const API &api) {
        const util::Description desc = util::Description::parse(
            "i : integer = -5\n"
            "n : number = 2.5\n"
            "b : bool = true\n"
            "s : string = \"a b\"\n"
            "v2f : vector2f = 1.5 -2\n"
            "v3f : vector3f = 1 2 3\n"
            "v4f : vector4f = 1 2 3 4.5\n"
            "v2i : vector2i = 1 2\n"
            "v3i : vector3i = 4 5 6\n"
            "v4i : vector4i = 0x10 -1 2 3\n"
            "ints : integer[3] = 1 2 3\n"
            "strs : string[2] = \"x\" \"y\"\n"
            "d {\n"
            "    x : integer = 1\n"
            "    inner { f : bool = false }\n"
            "}\n"
        );
        EXPECT_EQ(desc.size(), 16u);
        EXPECT_EQ(*desc.getInteger("i"), -5);
        EXPECT_EQ_F(*desc.getNumber("n"), 2.5f);
        EXPECT_EQ(*desc.getBool("b"), true);
        EXPECT_EQ(*desc.getString("s"), "a b");
        EXPECT_EQ_F(desc.getVector2f("v2f")->y, -2.0f);
        EXPECT_EQ_F(desc.getVector3f("v3f")->z, 3.0f);
        EXPECT_EQ_F(desc.getVector4f("v4f")->w, 4.5f);
        EXPECT_EQ(desc.getVector2i("v2i")->y, 2);
        EXPECT_EQ(desc.getVector3i("v3i")->z, 6);
        EXPECT_EQ(desc.getVector4i("v4i")->x, 16);
        EXPECT_EQ(desc.getVector4i("v4i")->y, -1);
        EXPECT_EQ(desc.getIntegers("ints"), std::vector<std::int64_t>({1, 2, 3}));
        EXPECT_EQ(desc.getStrings("strs"), std::vector<std::string>({"x", "y"}));

        const util::Description *d = desc.getDescription("d");
        EXPECT_TRUE(d != nullptr);
        EXPECT_EQ(*d->getInteger("x"), 1);
        EXPECT_EQ(*d->getDescription("inner")->getBool("f"), false);

        // any error makes the whole result empty
        EXPECT_TRUE(util::Description::parse("a : unknown = 1").empty());
        EXPECT_TRUE(util::Description::parse("a : integer[2] = 1").empty());
        EXPECT_TRUE(util::Description::parse("a : integer 1").empty());
        EXPECT_TRUE(util::Description::parse("d { a : integer = 1").empty());
        EXPECT_TRUE(util::Description::parse("d { a : integer = x }").empty());
        EXPECT_TRUE(util::Description::parse("a = 1").empty());

        return true;
    }

    bool util_description_parse_layout_test(const API &api) {
        const util::Description desc = util::Description::parse(
            "a\t:\tinteger\t=\t1\r\n"
            "b : integer = 2 c : string = \"x\"\r\n"
            "d { x : integer = 3 inner { y : integer = 4 } }\r\n"
            "e { }\r\n"
        );
        EXPECT_EQ(desc.size(), 5u);
        EXPECT_EQ(*desc.getInteger("a"), 1);
        EXPECT_EQ(*desc.getInteger("b"), 2);
        EXPECT_EQ(*desc.getString("c"), "x");

        const util::Description *d = desc.getDescription("d");
        EXPECT_TRUE(d != nullptr);
        EXPECT_EQ(d->size(), 2u);
        EXPECT_EQ(*d->getInteger("x"), 3);
        EXPECT_EQ(*d->getDescription("inner")->getInteger("y"), 4);

        const util::Description *e = desc.getDescription("e");
        EXPECT_TRUE(e != nullptr);
        EXPECT_TRUE(e->empty());

        EXPECT_TRUE(util::Description::parse("").empty());
        EXPECT_TRUE(util::Description::parse(" \t\r\n ").empty());

        const std::string text = "a : integer = 1 b : integer = 2";
        const util::Description cut = util::Description::parse(reinterpret_cast<const std::uint8_t *>(text.data()), 15);
        EXPECT_EQ(cut.size(), 1u);
        EXPECT_EQ(*cut.getInteger("a"), 1);
        EXPECT_EQ(cut.getInteger("b"), nullptr);
        EXPECT_TRUE(util::Description::parse(reinterpret_cast<const std::uint8_t *>(text.data()), 14).empty());

        return true;
    }

    bool util_description_parse_values_test(const API &api) {
        const util::Description desc = util::Description::parse(
            "b1 : bool = yes b2 : bool = 1 b3 : bool = TRUE b4 : bool = True\n"
            "n1 : number = 0.1 n2 : number = 16777217\n"
            "i1 : integer = 9000000000 i2 : integer = -0x10\n"
            "s1 : string = \"a : b = { c }\" s2 : string = \"\" s3 : string = \"x\ty\r\nz\"\n"
            "d { s : string = \"{ a } { }\" }\n"
            "e : integer[0] = f : integer = 2\n"
            "a : integer = 1 a : string = \"x\"\n"
        );
        EXPECT_EQ(*desc.getBool("b1"), false);
        EXPECT_EQ(*desc.getBool("b2"), false);
        EXPECT_EQ(*desc.getBool("b3"), false);
        EXPECT_EQ(*desc.getBool("b4"), false);
        EXPECT_EQ(*desc.getNumber("n1"), double(0.1f));
        EXPECT_EQ(*desc.getNumber("n2"), 16777216.0);
        EXPECT_EQ(*desc.getInteger("i1"), 9000000000);
        EXPECT_EQ(*desc.getInteger("i2"), -16);
        EXPECT_EQ(*desc.getString("s1"), "a : b = { c }");
        EXPECT_EQ(*desc.getString("s2"), "");
        EXPECT_EQ(*desc.getString("s3"), "x\ty\r\nz");
        EXPECT_EQ(*desc.getDescription("d")->getString("s"), "{ a } { }");
        EXPECT_EQ(desc.find("e"), desc.end());
        EXPECT_EQ(*desc.getInteger("f"), 2);
        EXPECT_EQ(*desc.getInteger("a"), 1);
        EXPECT_EQ(desc.getString("a"), nullptr);
        EXPECT_EQ(desc.getStrings("a"), std::vector<std::string>({"x"}));
        EXPECT_EQ(desc.size(), 15u);

        return true;
    }

    bool util_description_serialize_test(const API &api) {
        util::Description src;
        src.setInteger("i", -5);
        src.setNumber("n", -2.25);
        src.setBool("b", false);
        src.setString("s", "a b");
        src.setVector2f("v2f", math::vector2f(1.5f, -2.0f));
        src.setVector3f("v3f", math::vector3f(1.0f, 2.0f, 3.0f));
        src.setVector4f("v4f", math::vector4f(1.0f, 2.0f, 3.0f, 4.5f));
        src.setVector2i("v2i", math::vector2i(1, 2));
        src.setVector3i("v3i", math::vector3i(4, 5, 6));
        src.setVector4i("v4i", math::vector4i(7, -1, 2, 3));
        src.setInteger("ints", 1, false);
        src.setInteger("ints", 2, false);
        src.setString("strs", "x", false);
        src.setString("strs", "y", false);
        src.setBool("bools", true, false);
        src.setBool("bools", false, false);
        util::Description *d = src.setDescription("d");
        d->setInteger("x", 1);
        d->setDescription("inner")->setString("t", "z");
        d->setDescription("empty");

        const util::Description desc = util::Description::parse(util::Description::serialize(src));
        EXPECT_EQ(desc.size(), src.size());
        EXPECT_EQ(*desc.getInteger("i"), -5);
        EXPECT_EQ_F(*desc.getNumber("n"), -2.25f);
        EXPECT_EQ(*desc.getBool("b"), false);
        EXPECT_EQ(*desc.getString("s"), "a b");
        EXPECT_EQ_F(desc.getVector2f("v2f")->y, -2.0f);
        EXPECT_EQ_F(desc.getVector3f("v3f")->z, 3.0f);
        EXPECT_EQ_F(desc.getVector4f("v4f")->w, 4.5f);
        EXPECT_EQ(desc.getVector2i("v2i")->y, 2);
        EXPECT_EQ(desc.getVector3i("v3i")->z, 6);
        EXPECT_EQ(desc.getVector4i("v4i")->y, -1);
        EXPECT_EQ(desc.getIntegers("ints"), std::vector<std::int64_t>({1, 2}));
        EXPECT_EQ(desc.getStrings("strs"), std::vector<std::string>({"x", "y"}));
        EXPECT_EQ(*desc.getBool("bools"), true);

        const util::Description *rd = desc.getDescription("d");
        EXPECT_TRUE(rd != nullptr);
        EXPECT_EQ(rd->size(), 3u);
        EXPECT_EQ(*rd->getInteger("x"), 1);
        EXPECT_EQ(*rd->getDescription("inner")->getString("t"), "z");
        EXPECT_TRUE(rd->getDescription("empty")->empty());

        return true;
    }

    bool util_description_serialize_text_test(const API &api) {
        util::Description src;
        src.setInteger("b", 2);
        src.setNumber("a", 1.23456);
        src.setString("c", "x", false);
        src.setString("c", "y", false);
        src.setBool("f", true, false);
        src.setBool("f", false, false);
        src.setVector2f("v", math::vector2f(1e-5f, -0.5f));
        util::Description *d = src.setDescription("d");
        d->setInteger("x", 1);
        d->setDescription("e")->setInteger("y", 2);

        const std::string text = util::Description::serialize(src);
        EXPECT_EQ(text,
            "a : number = 1.2346\r\n"
            "b : integer = 2\r\n"
            "c : string[2] = \"x\"  \"y\"\r\n"
            "d {\r\n"
            "    e {\r\n"
            "        y : integer = 2\r\n"
            "    }\r\n\r\n"
            "    x : integer = 1\r\n"
            "}\r\n\r\n"
            "f : bool = true\r\n"
            "f : bool = false\r\n"
            "v : vector2f = 0.0000 -0.5000\r\n"
        );

        const util::Description desc = util::Description::parse(text);
        EXPECT_EQ(desc.size(), src.size());
        EXPECT_EQ_F(*desc.getNumber("a"), 1.2346f);
        EXPECT_EQ_F(desc.getVector2f("v")->x, 0.0f);
        auto f = desc.find("f");
        EXPECT_EQ(std::get<bool>(f->second), true);
        EXPECT_EQ(std::get<bool>((++f)->second), false);

        EXPECT_EQ(util::Description::serialize(util::Description()), "");

        return true;
    }

    bool util_description_serialize_mixed_types_test(const API &api) {
        const util::Description values = util::Description::parse(util::Description::serialize(util::Description::parse("a : integer = 1 a : string = \"x\"")));
        EXPECT_EQ(values.size(), 2u);
        EXPECT_EQ(values.getIntegers("a"), std::vector<std::int64_t>({1}));
        EXPECT_EQ(values.getStrings("a"), std::vector<std::string>({"x"}));

        const util::Description block = util::Description::parse(util::Description::serialize(util::Description::parse("a : integer = 1 a { }")));
        EXPECT_EQ(block.size(), 2u);
        EXPECT_EQ(block.getIntegers("a"), std::vector<std::int64_t>({1}));
        EXPECT_EQ(block.getDescriptions("a").size(), 1u);

        return true;
    }

    bool util_description_mixed_type_name_accessors_test(const API &api) {
        util::Description desc = util::Description::parse("a : integer = 1 a : string = \"x\" a { b : bool = true }");
        EXPECT_EQ(desc.size(), 3u);
        EXPECT_EQ(*desc.getInteger("a"), 1);
        EXPECT_EQ(desc.getString("a"), nullptr);
        EXPECT_EQ(desc.getDescription("a"), nullptr);
        EXPECT_EQ(desc.getString("a", "def"), "def");

        EXPECT_FALSE(desc.setString("a", "y"));
        EXPECT_FALSE(desc.setString("a", "y", false));
        EXPECT_EQ(desc.setDescription("a"), nullptr);
        EXPECT_EQ(desc.size(), 3u);
        EXPECT_EQ(desc.getStrings("a"), std::vector<std::string>({"x"}));

        EXPECT_TRUE(desc.setInteger("a", 5));
        EXPECT_EQ(desc.size(), 3u);
        EXPECT_EQ(desc.getIntegers("a"), std::vector<std::int64_t>({5}));

        EXPECT_EQ(desc.getStrings().at("a"), "x");
        EXPECT_TRUE(*desc.getDescriptions().at("a")->getBool("b"));

        util::Description block;
        block.setDescription("a");
        EXPECT_FALSE(block.setInteger("a", 1));
        EXPECT_FALSE(block.setInteger("a", 1, false));
        EXPECT_EQ(block.size(), 1u);

        return true;
    }

    bool util_description_serialize_repeated_blocks_test(const API &api) {
        const std::string text = util::Description::serialize(util::Description::parse(
            "item { x : integer[2] = 1 2 tag : string = \"a\" sub { y : number = 0.5 } sub { y : number = 1.5 } } "
            "item { x : integer = 3 } item { } "
            "a : integer[2] = 1 2 a { z : bool = true } a : integer = 3"
        ));
        EXPECT_EQ(text,
            "a : integer[2] = 1  2\r\n"
            "a {\r\n"
            "    z : bool = true\r\n"
            "}\r\n\r\n"
            "a : integer = 3\r\n"
            "item {\r\n"
            "    sub {\r\n"
            "        y : number = 0.5000\r\n"
            "    }\r\n\r\n"
            "    sub {\r\n"
            "        y : number = 1.5000\r\n"
            "    }\r\n\r\n"
            "    tag : string = \"a\"\r\n"
            "    x : integer[2] = 1  2\r\n"
            "}\r\n\r\n"
            "item {\r\n"
            "    x : integer = 3\r\n"
            "}\r\n\r\n"
            "item {\r\n"
            "}\r\n\r\n"
        );

        const util::Description desc = util::Description::parse(text);
        const std::vector<const util::Description *> items = desc.getDescriptions("item");
        EXPECT_EQ(items.size(), 3u);
        EXPECT_EQ(items[0]->getIntegers("x"), std::vector<std::int64_t>({1, 2}));
        EXPECT_EQ(items[1]->getIntegers("x"), std::vector<std::int64_t>({3}));
        EXPECT_TRUE(items[2]->getIntegers("x").empty());
        const std::vector<const util::Description *> subs = items[0]->getDescriptions("sub");
        EXPECT_EQ(subs.size(), 2u);
        EXPECT_EQ_F(*subs[0]->getNumber("y"), 0.5f);
        EXPECT_EQ_F(*subs[1]->getNumber("y"), 1.5f);
        EXPECT_EQ(desc.getIntegers("a"), std::vector<std::int64_t>({1, 2, 3}));
        EXPECT_EQ(desc.getDescriptions("a").size(), 1u);
        EXPECT_EQ(util::Description::serialize(desc), text);

        return true;
    }

    bool util_description_collections_test(const API &api) {
        util::Description desc;
        desc.setInteger("a", 1);
        desc.setInteger("b", 2);
        desc.setInteger("b", 3, false);
        desc.setNumber("n", 1.5);
        desc.setString("s", "x");
        desc.setVector2f("v2f", math::vector2f(1.0f, 2.0f));
        desc.setVector3f("v3f", math::vector3f(1.0f, 2.0f, 3.0f));
        desc.setVector4f("v4f", math::vector4f(1.0f, 2.0f, 3.0f, 4.0f));
        desc.setVector2i("v2i", math::vector2i(1, 2));
        desc.setVector3i("v3i", math::vector3i(1, 2, 3));
        desc.setVector4i("v4i", math::vector4i(1, 2, 3, 4));
        desc.setDescription("d")->setInteger("x", 1);
        desc.setDescription("e")->setInteger("x", 2);

        // only values of requested type, first value for repeated name
        const std::unordered_map<std::string, std::int64_t> ints = desc.getIntegers();
        EXPECT_EQ(ints.size(), 2u);
        EXPECT_EQ(ints.at("a"), 1);
        EXPECT_EQ(ints.at("b"), 2);
        EXPECT_EQ(desc.getNumbers().size(), 1u);
        EXPECT_EQ_F(desc.getNumbers().at("n"), 1.5f);
        EXPECT_EQ(desc.getStrings().size(), 1u);
        EXPECT_EQ(desc.getStrings().at("s"), "x");
        EXPECT_EQ_F(desc.getVector2fs().at("v2f").y, 2.0f);
        EXPECT_EQ_F(desc.getVector3fs().at("v3f").z, 3.0f);
        EXPECT_EQ_F(desc.getVector4fs().at("v4f").w, 4.0f);
        EXPECT_EQ(desc.getVector2is().at("v2i").y, 2);
        EXPECT_EQ(desc.getVector3is().at("v3i").z, 3);
        EXPECT_EQ(desc.getVector4is().at("v4i").w, 4);
        EXPECT_EQ(desc.getVector3fs().size(), 1u);
        EXPECT_EQ(desc.getVector3is().size(), 1u);
        EXPECT_TRUE(util::Description().getIntegers().empty());

        const std::map<std::string, const util::Description *> descs = desc.getDescriptions();
        EXPECT_EQ(descs.size(), 2u);
        EXPECT_EQ(*descs.at("d")->getInteger("x"), 1);
        EXPECT_EQ(*descs.at("e")->getInteger("x"), 2);

        // all nested descriptions with the same name
        const util::Description list = util::Description::parse(
            "item { x : integer = 1 }\n"
            "item { x : integer = 2 }\n"
            "item : integer = 3\n"
            "other { x : integer = 4 }\n"
        );
        EXPECT_EQ(list.size(), 4u);
        const std::vector<const util::Description *> items = list.getDescriptions("item");
        EXPECT_EQ(items.size(), 2u);
        EXPECT_EQ(*items[0]->getInteger("x"), 1);
        EXPECT_EQ(*items[1]->getInteger("x"), 2);
        EXPECT_EQ(list.getDescriptions().size(), 2u);
        EXPECT_EQ(*list.getDescriptions().at("item")->getInteger("x"), 1);
        EXPECT_TRUE(list.getDescriptions("missing").empty());

        return true;
    }

    bool util_description_typed_arrays_parse_test(const API &api) {
        const util::Description desc = util::Description::parse(
            "n : number[3] = 1.5 -2 0.25\n"
            "b : bool[3] = true false true\n"
            "v2f : vector2f[2] = 1 2  3 4\n"
            "v3f : vector3f[2] = 1 2 3  4 5 6\n"
            "v4f : vector4f[2] = 1 2 3 4  5 6 7 8.5\n"
            "v2i : vector2i[2] = 1 2  3 4\n"
            "v3i : vector3i[2] = 1 2 3  4 5 6\n"
            "v4i : vector4i[2] = 1 2 3 4  5 6 7 -8\n"
        );
        EXPECT_EQ(desc.size(), 18u);
        EXPECT_EQ(desc.getNumbers("n"), std::vector<double>({1.5, -2.0, 0.25}));
        EXPECT_EQ(*desc.getBool("b"), true);
        EXPECT_EQ_F(desc.getVector2fs("v2f")[0].x, 1.0f);
        EXPECT_EQ_F(desc.getVector2fs("v2f")[1].y, 4.0f);
        EXPECT_EQ_F(desc.getVector3fs("v3f")[0].x, 1.0f);
        EXPECT_EQ_F(desc.getVector3fs("v3f")[1].z, 6.0f);
        EXPECT_EQ_F(desc.getVector4fs("v4f")[0].x, 1.0f);
        EXPECT_EQ_F(desc.getVector4fs("v4f")[1].w, 8.5f);
        EXPECT_EQ(desc.getVector2is("v2i"), std::vector<math::vector2i>({{1, 2}, {3, 4}}));
        EXPECT_EQ(desc.getVector3is("v3i"), std::vector<math::vector3i>({{1, 2, 3}, {4, 5, 6}}));
        EXPECT_EQ(desc.getVector4is("v4i"), std::vector<math::vector4i>({{1, 2, 3, 4}, {5, 6, 7, -8}}));

        EXPECT_TRUE(util::Description::parse("v : vector2i[2] = 1 2 3").empty());
        EXPECT_TRUE(util::Description::parse("b : bool[2] = true").empty());

        return true;
    }

    bool util_description_typed_arrays_serialize_test(const API &api) {
        util::Description src;
        for (int i = 0; i < 3; i++) {
            src.setNumber("n", 0.5 * i, false);
            src.setBool("b", i != 1, false);
            src.setVector2f("v2f", math::vector2f(float(i), 1.0f), false);
            src.setVector3f("v3f", math::vector3f(float(i), 1.0f, 2.0f), false);
            src.setVector4f("v4f", math::vector4f(float(i), 1.0f, 2.0f, 3.0f), false);
            src.setVector2i("v2i", math::vector2i(i, -1), false);
            src.setVector3i("v3i", math::vector3i(i, -1, 2), false);
            src.setVector4i("v4i", math::vector4i(i, -1, 2, 3), false);
        }

        const util::Description desc = util::Description::parse(util::Description::serialize(src));
        EXPECT_EQ(desc.size(), 24u);
        EXPECT_EQ(desc.getNumbers("n"), std::vector<double>({0.0, 0.5, 1.0}));
        EXPECT_EQ(*desc.getBool("b"), true);
        EXPECT_EQ_F(desc.getVector2fs("v2f")[2].x, 2.0f);
        EXPECT_EQ_F(desc.getVector3fs("v3f")[2].x, 2.0f);
        EXPECT_EQ_F(desc.getVector4fs("v4f")[2].x, 2.0f);
        EXPECT_EQ_F(desc.getVector4fs("v4f")[1].w, 3.0f);
        EXPECT_EQ(desc.getVector2is("v2i"), src.getVector2is("v2i"));
        EXPECT_EQ(desc.getVector3is("v3i"), src.getVector3is("v3i"));
        EXPECT_EQ(desc.getVector4is("v4i"), src.getVector4is("v4i"));

        return true;
    }

    bool util_easing_test(const API &api) {
        core::Easing easing (core::Easing::Formula::INCUBIC, 2.0f);
        int reached0 = 0, reached1 = 0;
        const auto update = [&](float dtSec) {
            return easing.update(dtSec, [&reached0] { reached0++; }, [&reached1] { reached1++; });
        };

        // starts at 0 heading to 0
        EXPECT_FALSE(easing.inProgress());
        EXPECT_FALSE(update(1.0f));
        EXPECT_EQ(reached0, 0);
        EXPECT_EQ_F(easing.getKoeff(), 0.0f);

        // halfway to 1 with formula applied
        easing.goTo_1();
        EXPECT_TRUE(easing.inProgress());
        EXPECT_TRUE(update(1.0f));
        EXPECT_EQ_F(easing.getKoeff(), 0.125f);
        EXPECT_EQ(reached1, 0);

        // overshoot is clamped, reached is called once
        EXPECT_FALSE(update(1.5f));
        EXPECT_EQ_F(easing.getKoeff(), 1.0f);
        EXPECT_FALSE(easing.inProgress());
        EXPECT_EQ(reached0, 0);
        EXPECT_EQ(reached1, 1);
        EXPECT_FALSE(update(1.0f));
        EXPECT_EQ(reached1, 1);

        // back to 0
        easing.goTo_0();
        EXPECT_TRUE(easing.inProgress());
        EXPECT_TRUE(update(1.0f));
        EXPECT_EQ_F(easing.getKoeff(), 0.125f);
        EXPECT_EQ(reached0, 0);
        EXPECT_FALSE(update(3.0f));
        EXPECT_EQ_F(easing.getKoeff(), 0.0f);
        EXPECT_EQ(reached0, 1);
        EXPECT_EQ(reached1, 1);

        // reaching 1 again calls it again
        easing.goTo_1();
        EXPECT_FALSE(update(4.0f));
        EXPECT_FALSE(update(1.0f));
        EXPECT_EQ(reached0, 1);
        EXPECT_EQ(reached1, 2);

        return true;
    }

    bool util_easing_formulas_test(const API &api) {
        core::Easing inout1 (core::Easing::Formula::INOUT1, 4.0f);
        core::Easing inout2 (core::Easing::Formula::INOUT2, 4.0f);
        core::Easing outcubic (core::Easing::Formula::OUTCUBIC, 4.0f);

        EXPECT_EQ_F(inout1.getKoeff(), 0.0f);
        EXPECT_EQ_F(inout2.getKoeff(), 0.0f);
        EXPECT_EQ_F(outcubic.getKoeff(), 0.0f);

        inout1.goTo_1();
        inout2.goTo_1();
        outcubic.goTo_1();
        inout1.update(1.0f, [] {}, [] {});
        inout2.update(1.0f, [] {}, [] {});
        outcubic.update(1.0f, [] {}, [] {});
        EXPECT_EQ_F(inout1.getKoeff(), 0.15625f);
        EXPECT_EQ_F(inout2.getKoeff(), 0.1f);
        EXPECT_EQ_F(outcubic.getKoeff(), 0.578125f);

        inout1.update(1.0f, [] {}, [] {});
        inout2.update(1.0f, [] {}, [] {});
        outcubic.update(1.0f, [] {}, [] {});
        EXPECT_EQ_F(inout1.getKoeff(), 0.5f);
        EXPECT_EQ_F(inout2.getKoeff(), 0.5f);
        EXPECT_EQ_F(outcubic.getKoeff(), 0.875f);

        inout1.update(2.0f, [] {}, [] {});
        inout2.update(2.0f, [] {}, [] {});
        outcubic.update(2.0f, [] {}, [] {});
        EXPECT_EQ_F(inout1.getKoeff(), 1.0f);
        EXPECT_EQ_F(inout2.getKoeff(), 1.0f);
        EXPECT_EQ_F(outcubic.getKoeff(), 1.0f);

        inout1.goTo_0();
        inout2.goTo_0();
        outcubic.goTo_0();
        inout1.update(2.0f, [] {}, [] {});
        inout2.update(2.0f, [] {}, [] {});
        outcubic.update(2.0f, [] {}, [] {});
        EXPECT_EQ_F(inout1.getKoeff(), 0.5f);
        EXPECT_EQ_F(inout2.getKoeff(), 0.5f);
        EXPECT_EQ_F(outcubic.getKoeff(), 0.875f);

        inout1.update(2.0f, [] {}, [] {});
        inout2.update(2.0f, [] {}, [] {});
        outcubic.update(2.0f, [] {}, [] {});
        EXPECT_EQ_F(inout1.getKoeff(), 0.0f);
        EXPECT_EQ_F(inout2.getKoeff(), 0.0f);
        EXPECT_EQ_F(outcubic.getKoeff(), 0.0f);

        return true;
    }

    bool util_easing_reverse_test(const API &api) {
        core::Easing easing (core::Easing::Formula::INOUT1, 2.0f);

        easing.goTo_1();
        easing.update(1.0f, [] {}, [] {});
        easing.goTo_0();
        EXPECT_TRUE(easing.update(0.5f, [] {}, [] {}));
        EXPECT_EQ_F(easing.getKoeff(), 0.15625f);
        EXPECT_TRUE(easing.inProgress());

        easing.goTo_1();
        EXPECT_TRUE(easing.update(0.5f, [] {}, [] {}));
        EXPECT_EQ_F(easing.getKoeff(), 0.5f);
        EXPECT_FALSE(easing.update(1.0f, [] {}, [] {}));
        EXPECT_EQ_F(easing.getKoeff(), 1.0f);

        easing.goTo_1();
        EXPECT_FALSE(easing.update(1.0f, [] {}, [] {}));
        EXPECT_FALSE(easing.inProgress());

        const auto koeffAfterLongDown = [](core::Easing::Formula f) {
            core::Easing e (f, 1.0f);
            e.goTo_1();
            e.update(1.0f, [] {}, [] {});
            e.goTo_0();
            e.update(0.3f, [] {}, [] {});
            e.update(10.0f, [] {}, [] {});
            return e.getKoeff();
        };
        EXPECT_EQ(koeffAfterLongDown(core::Easing::Formula::INOUT1), 0.0f);
        EXPECT_EQ(koeffAfterLongDown(core::Easing::Formula::INOUT2), 0.0f);
        EXPECT_EQ(koeffAfterLongDown(core::Easing::Formula::INCUBIC), 0.0f);
        EXPECT_EQ(koeffAfterLongDown(core::Easing::Formula::OUTCUBIC), 0.0f);

        return true;
    }

    bool util_easing_reached_callbacks_test(const API &api) {
        int reached0 = 0, reached1 = 0;
        const auto update = [&](core::Easing &e, float dtSec) {
            return e.update(dtSec, [&reached0] { reached0++; }, [&reached1] { reached1++; });
        };

        core::Easing easing (core::Easing::Formula::INOUT1, 1.0f);
        easing.goTo_1();
        EXPECT_FALSE(update(easing, 2.0f));
        EXPECT_EQ(reached1, 1);

        easing.goTo_0();
        easing.goTo_1();
        EXPECT_FALSE(update(easing, 1.0f));
        EXPECT_EQ(reached0, 0);
        EXPECT_EQ(reached1, 1);

        core::Easing instant (core::Easing::Formula::INCUBIC, 0.0f);
        instant.goTo_1();
        EXPECT_FALSE(update(instant, 0.001f));
        EXPECT_EQ_F(instant.getKoeff(), 1.0f);
        EXPECT_EQ(reached1, 2);
        EXPECT_FALSE(update(instant, 0.001f));
        EXPECT_EQ(reached0, 0);
        EXPECT_EQ(reached1, 2);

        return true;
    }

    bool util_space_map_pairing_test(const API &api) {
        core::SpaceMapXZ map (1.0f);
        std::vector<core::SpaceMapXZ::ObjectId> around;

        const auto a = map.addObject({0.0f, 0.0f, 0.0f}, 0.3f);
        const auto b = map.addObject({0.5f, 0.0f, 0.0f}, 0.3f);
        const auto c = map.addObject({2.0f, 0.0f, 0.0f}, 0.3f);
        const auto d = map.addObject({-0.3f, 1.0f, 0.0f}, 0.3f);
        const auto e = map.addObject({-0.6f, 0.0f, 0.0f}, 0.4f);

        // pair is reported by smaller id only, Y is ignored, far objects are skipped
        map.getPairingObjectsAround(a, around);
        EXPECT_EQ(around.size(), 3u);
        EXPECT_TRUE(std::find(around.begin(), around.end(), b) != around.end());
        EXPECT_TRUE(std::find(around.begin(), around.end(), d) != around.end());
        EXPECT_TRUE(std::find(around.begin(), around.end(), e) != around.end());
        map.getPairingObjectsAround(b, around);
        EXPECT_TRUE(around.empty());
        map.getPairingObjectsAround(c, around);
        EXPECT_TRUE(around.empty());
        map.getPairingObjectsAround(d, around);
        EXPECT_EQ(around.size(), 1u);
        EXPECT_EQ(around[0], e);

        return true;
    }

    bool util_space_map_levels_test(const API &api) {
        core::SpaceMapXZ map (1.0f);
        std::vector<core::SpaceMapXZ::ObjectId> around;

        const auto big = map.addObject({0.0f, 0.0f, 0.0f}, 5.0f);
        const auto near = map.addObject({5.0f, 0.0f, 0.0f}, 0.2f);
        const auto far = map.addObject({8.0f, 0.0f, 0.0f}, 0.2f);

        // small object pairs with big one from higher level, big one doesn't look at lower levels
        map.getPairingObjectsAround(near, around);
        EXPECT_EQ(around.size(), 1u);
        EXPECT_EQ(around[0], big);
        map.getPairingObjectsAround(far, around);
        EXPECT_TRUE(around.empty());
        map.getPairingObjectsAround(big, around);
        EXPECT_TRUE(around.empty());

        return true;
    }

    bool util_space_map_move_remove_test(const API &api) {
        core::SpaceMapXZ map (1.0f);
        std::vector<core::SpaceMapXZ::ObjectId> around;

        const auto p0 = map.addObject({0.0f, 0.0f, 0.0f}, 0.3f);
        const auto p1 = map.addObject({0.1f, 0.0f, 0.0f}, 0.3f);
        const auto p2 = map.addObject({0.2f, 0.0f, 0.0f}, 0.3f);

        // removing from the cell keeps others reachable
        map.removeObject(p0);
        map.getPairingObjectsAround(p1, around);
        EXPECT_EQ(around.size(), 1u);
        EXPECT_EQ(around[0], p2);

        // moving to other cell and back
        map.moveObject(p2, {5.0f, 0.0f, 0.0f});
        map.getPairingObjectsAround(p1, around);
        EXPECT_TRUE(around.empty());
        map.moveObject(p2, {0.2f, 0.0f, 3.0f});
        map.moveObject(p2, {0.2f, 0.0f, 0.0f});
        map.getPairingObjectsAround(p1, around);
        EXPECT_EQ(around.size(), 1u);
        EXPECT_EQ(around[0], p2);

        // removed id is reused
        map.removeObject(p2);
        map.getPairingObjectsAround(p1, around);
        EXPECT_TRUE(around.empty());
        EXPECT_EQ(map.addObject({0.0f, 0.0f, 0.0f}, 0.3f), p2);

        return true;
    }

    bool util_space_map_neighbor_cells_test(const API &api) {
        std::vector<core::SpaceMapXZ::ObjectId> around;
        {
            core::SpaceMapXZ map (1.0f);
            const auto a = map.addObject({-0.4f, 0.0f, -0.4f}, 0.3f);
            const auto b = map.addObject({-0.7f, 0.0f, -0.7f}, 0.3f);
            map.getPairingObjectsAround(a, around);
            EXPECT_EQ(around.size(), 1u);
            EXPECT_EQ(around[0], b);
        }
        {
            core::SpaceMapXZ map (1.0f);
            const auto a = map.addObject({0.0f, 0.0f, 0.4f}, 0.3f);
            const auto b = map.addObject({0.0f, 0.0f, 0.6f}, 0.3f);
            map.getPairingObjectsAround(a, around);
            EXPECT_EQ(around.size(), 1u);
            EXPECT_EQ(around[0], b);
        }
        {
            core::SpaceMapXZ map (1.0f);
            const auto a = map.addObject({0.0f, 0.0f, 0.0f}, 0.25f);
            map.addObject({0.5f, 0.0f, 0.0f}, 0.25f);
            map.getPairingObjectsAround(a, around);
            EXPECT_TRUE(around.empty());
        }
        {
            core::SpaceMapXZ map (1.0f);
            const auto a = map.addObject({-0.4f, 0.0f, 0.0f}, 0.3f);
            const auto b = map.addObject({-0.3f, 0.0f, 0.0f}, 0.3f);
            map.getPairingObjectsAround(a, around);
            EXPECT_EQ(around.size(), 1u);
            map.moveObject(b, {0.3f, 0.0f, 0.0f});
            map.getPairingObjectsAround(a, around);
            EXPECT_TRUE(around.empty());
        }
        {
            core::SpaceMapXZ map (1.0f);
            const auto big0 = map.addObject({1.0f, 0.0f, 0.0f}, 1.5f);
            const auto big1 = map.addObject({3.0f, 0.0f, 0.0f}, 1.5f);
            map.addObject({2.0f, 0.0f, 0.0f}, 0.3f);
            map.getPairingObjectsAround(big0, around);
            EXPECT_EQ(around.size(), 1u);
            EXPECT_EQ(around[0], big1);
            map.getPairingObjectsAround(big1, around);
            EXPECT_TRUE(around.empty());
        }

        return true;
    }

    bool util_space_map_objects_in_radius_test(const API &api) {
        core::SpaceMapXZ map (1.0f);
        std::vector<core::SpaceMapXZ::ObjectId> found = {core::SpaceMapXZ::INVALID_ID};

        map.getObjectsInRadius({0.0f, 0.0f, 0.0f}, 1.0f, found);
        EXPECT_TRUE(found.empty());

        const auto inside = map.addObject({0.25f, 0.0f, 0.0f}, 0.25f);
        const auto touching = map.addObject({1.5f, 0.0f, 0.0f}, 0.5f);
        const auto bigTouching = map.addObject({0.0f, 0.0f, 9.0f}, 8.0f);
        const auto nearBorder = map.addObject({-0.75f, 0.0f, -0.75f}, 0.2f);
        map.addObject({0.0f, 0.0f, -2.25f}, 0.25f);
        map.addObject({1.0f, 0.0f, 1.0f}, 0.2f);
        map.addObject({0.0f, 0.0f, 10.0f}, 8.5f);

        for (const float y : {0.0f, 5.0f}) {
            map.getObjectsInRadius({0.0f, y, 0.0f}, 1.0f, found);
            std::sort(found.begin(), found.end());
            EXPECT_TRUE(found == std::vector<core::SpaceMapXZ::ObjectId>({inside, touching, bigTouching, nearBorder}));
        }

        return true;
    }

    bool util_space_map_objects_in_radius_changes_test(const API &api) {
        using Ids = std::vector<core::SpaceMapXZ::ObjectId>;
        core::SpaceMapXZ map (1.0f);
        Ids found;
        const auto query = [&](const math::vector3f &position, float radius) {
            map.getObjectsInRadius(position, radius, found);
            std::sort(found.begin(), found.end());
            return found;
        };

        const auto small = map.addObject({0.25f, 0.0f, 0.0f}, 0.25f);
        const auto big = map.addObject({-10.0f, 0.0f, 0.0f}, 3.0f);
        EXPECT_TRUE(query({0.0f, 0.0f, 0.0f}, 0.5f) == Ids({small}));

        map.moveObject(small, {3.0f, 0.0f, 0.0f});
        EXPECT_TRUE(query({0.0f, 0.0f, 0.0f}, 0.5f).empty());
        EXPECT_TRUE(query({3.0f, 0.0f, 0.0f}, 0.5f) == Ids({small}));

        map.moveObject(big, {10.0f, 0.0f, 0.0f});
        EXPECT_TRUE(query({-10.0f, 0.0f, 0.0f}, 1.0f).empty());
        EXPECT_TRUE(query({14.0f, 0.0f, 0.0f}, 1.0f) == Ids({big}));
        EXPECT_TRUE(query({14.25f, 0.0f, 0.0f}, 1.0f).empty());
        EXPECT_TRUE(query({10.0f, 0.0f, 3.5f}, 0.5f) == Ids({big}));

        map.moveObject(small, {3.0f, 7.0f, 0.0f});
        EXPECT_TRUE(query({3.0f, 0.0f, 0.0f}, 0.5f) == Ids({small}));

        map.removeObject(small);
        EXPECT_TRUE(query({3.0f, 0.0f, 0.0f}, 0.5f).empty());
        EXPECT_EQ(map.addObject({-5.0f, 0.0f, -5.0f}, 0.25f), small);
        EXPECT_TRUE(query({3.0f, 0.0f, 0.0f}, 0.5f).empty());
        EXPECT_TRUE(query({-5.0f, 0.0f, -5.0f}, 0.5f) == Ids({small}));

        const auto edge = map.addObject({10.0f, 0.0f, 2.5f}, 0.5f);
        EXPECT_TRUE(query({10.0f, 0.0f, 2.0f}, 0.0f) == Ids({big, edge}));
        return true;
    }

    bool util_space_map_cell_bookkeeping_test(const API &api) {
        core::SpaceMapXZ map (1.0f);
        std::vector<core::SpaceMapXZ::ObjectId> inCell, around;
        const auto position = [](core::SpaceMapXZ::ObjectId id) {
            return math::vector3f{-0.175f + 0.05f * float(id), 0.0f, 0.0f};
        };
        const auto partnersAreValid = [&] {
            for (auto it = inCell.begin(); it != inCell.end(); ++it) {
                map.getPairingObjectsAround(*it, around);
                std::sort(around.begin(), around.end());
                if (around != std::vector<core::SpaceMapXZ::ObjectId>(it + 1, inCell.end())) {
                    return false;
                }
            }
            return true;
        };
        const auto remove = [&](std::size_t index) {
            map.removeObject(inCell[index]);
            inCell.erase(inCell.begin() + index);
        };
        const auto moveOut = [&](std::size_t index) {
            const auto id = inCell[index];
            map.moveObject(id, {5.0f, 0.0f, 0.0f});
            inCell.erase(inCell.begin() + index);
            return id;
        };
        const auto moveBack = [&](core::SpaceMapXZ::ObjectId id) {
            map.moveObject(id, position(id));
            inCell.insert(std::lower_bound(inCell.begin(), inCell.end(), id), id);
        };

        for (core::SpaceMapXZ::ObjectId i = 0; i < 8; i++) {
            inCell.push_back(map.addObject(position(i), 0.3f));
        }
        EXPECT_TRUE(partnersAreValid());
        remove(3);
        EXPECT_TRUE(partnersAreValid());
        remove(0);
        EXPECT_TRUE(partnersAreValid());
        remove(5);
        EXPECT_TRUE(partnersAreValid());
        remove(2);
        EXPECT_TRUE(partnersAreValid());

        const auto moved = moveOut(1);
        EXPECT_TRUE(partnersAreValid());
        map.getPairingObjectsAround(moved, around);
        EXPECT_TRUE(around.empty());
        moveBack(moved);
        EXPECT_TRUE(partnersAreValid());

        for (int i = 0; i < 1000; i++) {
            map.addObject({10.0f + 2.0f * float(i), 0.0f, 0.0f}, 0.3f);
        }
        moveBack(moveOut(0));
        EXPECT_TRUE(partnersAreValid());
        remove(1);
        EXPECT_TRUE(partnersAreValid());

        return true;
    }

    bool util_space_map_id_reuse_test(const API &api) {
        core::SpaceMapXZ map (1.0f);
        std::vector<core::SpaceMapXZ::ObjectId> around;

        const auto a = map.addObject({0.0f, 0.0f, 0.0f}, 0.3f);
        const auto b = map.addObject({0.1f, 0.0f, 0.0f}, 0.3f);
        const auto c = map.addObject({0.2f, 0.0f, 0.0f}, 0.3f);
        const auto small = map.addObject({11.0f, 0.0f, 0.0f}, 0.3f);

        map.removeObject(c);
        map.removeObject(b);
        EXPECT_EQ(map.addObject({10.0f, 0.0f, 0.0f}, 3.0f), b);
        map.getPairingObjectsAround(a, around);
        EXPECT_TRUE(around.empty());
        map.getPairingObjectsAround(small, around);
        EXPECT_EQ(around.size(), 1u);
        EXPECT_EQ(around[0], b);

        EXPECT_EQ(map.addObject({0.2f, 0.0f, 0.0f}, 0.3f), c);
        map.getPairingObjectsAround(a, around);
        EXPECT_EQ(around.size(), 1u);
        EXPECT_EQ(around[0], c);

        return true;
    }

    bool util_space_map_huge_radius_test(const API &api) {
        core::SpaceMapXZ map (1.0f);
        std::vector<core::SpaceMapXZ::ObjectId> around;

        const auto huge = map.addObject({0.0f, 0.0f, 0.0f}, 1.0e7f);
        const auto near0 = map.addObject({5000.0f, 0.0f, 0.0f}, 0.3f);
        const auto near1 = map.addObject({-5000.0f, 0.0f, 5000.0f}, 0.3f);
        map.addObject({3.0e7f, 0.0f, 0.0f}, 1.0e7f);

        map.getPairingObjectsAround(near0, around);
        EXPECT_EQ(around.size(), 1u);
        EXPECT_EQ(around[0], huge);
        map.getPairingObjectsAround(near1, around);
        EXPECT_EQ(around.size(), 1u);
        EXPECT_EQ(around[0], huge);
        map.getPairingObjectsAround(huge, around);
        EXPECT_TRUE(around.empty());

        return true;
    }

    bool util_space_map_cell_size_test(const API &api) {
        using Pairs = std::vector<std::pair<core::SpaceMapXZ::ObjectId, core::SpaceMapXZ::ObjectId>>;
        const core::SpaceMapXZ::ObjectId count = 40;
        core::SpaceMapXZ coarse (1.0f), fine (0.25f);
        const auto getPairs = [count](const core::SpaceMapXZ &map) {
            Pairs pairs;
            std::vector<core::SpaceMapXZ::ObjectId> around;
            for (core::SpaceMapXZ::ObjectId id = 0; id < count; id++) {
                map.getPairingObjectsAround(id, around);
                for (const auto other : around) {
                    pairs.emplace_back(std::min(id, other), std::max(id, other));
                }
            }
            std::sort(pairs.begin(), pairs.end());
            return pairs;
        };

        for (core::SpaceMapXZ::ObjectId i = 0; i < count; i++) {
            const math::vector3f position = {float(i % 7) * 0.45f - 1.5f, 0.0f, float(i % 5) * 0.55f - 1.2f};
            const float radius = 0.1f + float(i % 4) * 0.23f;
            coarse.addObject(position, radius);
            fine.addObject(position, radius);
        }

        const Pairs pairs = getPairs(coarse);
        EXPECT_FALSE(pairs.empty());
        EXPECT_TRUE(std::adjacent_find(pairs.begin(), pairs.end()) == pairs.end());
        EXPECT_TRUE(pairs == getPairs(fine));

        return true;
    }

    bool util_space_map_xz_brute_force_test(const API &api) {
        using Ids = std::vector<core::SpaceMapXZ::ObjectId>;
        const core::SpaceMapXZ::ObjectId count = 200;

        for (const math::vector3f offset : {math::vector3f{0.0f, 0.0f, 0.0f}, math::vector3f{-3000.0f, 0.0f, 2000.0f}}) {
            core::SpaceMapXZ map (1.0f);
            std::vector<math::vector3f> positions;
            std::vector<float> radii;
            const auto distanceSq = [](const math::vector3f &a, const math::vector3f &b) {
                return (a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z);
            };

            for (core::SpaceMapXZ::ObjectId i = 0; i < count; i++) {
                positions.push_back(offset + math::vector3f{float((i * 7919) % 1281) / 16.0f - 40.0f, float(i % 9), float((i * 3571) % 1281) / 16.0f - 40.0f});
                radii.push_back(float(1 + (i * 31) % 96) / 16.0f);
                map.addObject(positions[i], radii[i]);
            }

            std::vector<std::pair<core::SpaceMapXZ::ObjectId, core::SpaceMapXZ::ObjectId>> reported, expected;
            Ids found;
            for (core::SpaceMapXZ::ObjectId i = 0; i < count; i++) {
                map.getPairingObjectsAround(i, found);
                for (const auto other : found) {
                    reported.emplace_back(std::min(i, other), std::max(i, other));
                }
                for (core::SpaceMapXZ::ObjectId k = i + 1; k < count; k++) {
                    if (distanceSq(positions[i], positions[k]) < (radii[i] + radii[k]) * (radii[i] + radii[k])) {
                        expected.emplace_back(i, k);
                    }
                }
            }
            std::sort(reported.begin(), reported.end());
            EXPECT_FALSE(expected.empty());
            EXPECT_TRUE(reported == expected);

            for (core::SpaceMapXZ::ObjectId q = 0; q < 20; q++) {
                const math::vector3f center = offset + math::vector3f{float((q * 331) % 1281) / 16.0f - 40.0f, 0.0f, float((q * 577) % 1281) / 16.0f - 40.0f};
                for (const float radius : {0.0f, 5.0f}) {
                    Ids inRadius;
                    for (core::SpaceMapXZ::ObjectId i = 0; i < count; i++) {
                        if (distanceSq(positions[i], center) <= (radii[i] + radius) * (radii[i] + radius)) {
                            inRadius.push_back(i);
                        }
                    }
                    map.getObjectsInRadius(center, radius, found);
                    std::sort(found.begin(), found.end());
                    EXPECT_TRUE(found == inRadius);
                }
            }
        }

        return true;
    }

    bool util_space_map_ray_test(const API &api) {
        core::SpaceMap map (1.0f);
        std::vector<core::SpaceMap::ObjectId> along;
        const auto collect = [&along] {
            along.clear();
            return [&along](core::SpaceMap::ObjectId id) { along.push_back(id); return true; };
        };
        const auto contains = [&along](core::SpaceMap::ObjectId id) {
            return std::find(along.begin(), along.end(), id) != along.end();
        };

        const auto small = map.addObject({1.8f, -0.2f, -0.2f, 2.2f, 0.2f, 0.2f});
        const auto straddling = map.addObject({4.3f, -0.2f, -0.2f, 4.7f, 0.2f, 0.2f});
        const auto big = map.addObject({8.0f, -3.0f, -3.0f, 14.0f, 3.0f, 3.0f});
        map.addObject({2.0f, 1.0f, 0.0f, 2.4f, 1.4f, 0.4f});
        map.addObject({-3.2f, -0.2f, -0.2f, -2.8f, 0.2f, 0.2f});

        // crossed objects from all levels, near and behind are skipped
        map.nearestObjectsAlongTheRay({0.0f, 0.0f, 0.0f}, {20.0f, 0.0f, 0.0f}, collect());
        EXPECT_EQ(along.size(), 3u);
        EXPECT_TRUE(contains(small) && contains(straddling) && contains(big));

        // segment ends before far objects
        map.nearestObjectsAlongTheRay({0.0f, 0.0f, 0.0f}, {3.0f, 0.0f, 0.0f}, collect());
        EXPECT_EQ(along.size(), 1u);
        EXPECT_EQ(along[0], small);

        // moved and removed
        map.moveObject(small, {1.8f, 2.0f, -0.2f, 2.2f, 2.4f, 0.2f});
        map.nearestObjectsAlongTheRay({0.0f, 0.0f, 0.0f}, {3.0f, 0.0f, 0.0f}, collect());
        EXPECT_TRUE(along.empty());
        map.removeObject(straddling);
        map.nearestObjectsAlongTheRay({0.0f, 0.0f, 0.0f}, {20.0f, 0.0f, 0.0f}, collect());
        EXPECT_EQ(along.size(), 1u);
        EXPECT_EQ(along[0], big);

        return true;
    }

    bool util_space_map_diagonal_ray_test(const API &api) {
        core::SpaceMap map (1.0f);
        std::vector<core::SpaceMap::ObjectId> along;
        const auto collect = [&along] {
            along.clear();
            return [&along](core::SpaceMap::ObjectId id) { along.push_back(id); return true; };
        };

        const auto hit = map.addObject({2.6f, 2.6f, 2.6f, 3.0f, 3.0f, 3.0f});
        map.addObject({2.6f, 0.6f, 2.6f, 3.0f, 1.0f, 3.0f});
        map.addObject({0.6f, 2.6f, 0.6f, 1.0f, 3.0f, 1.0f});

        map.nearestObjectsAlongTheRay({0.0f, 0.0f, 0.0f}, {4.0f, 4.0f, 4.0f}, collect());
        EXPECT_EQ(along.size(), 1u);
        EXPECT_EQ(along[0], hit);
        map.nearestObjectsAlongTheRay({4.0f, 4.0f, 4.0f}, {-4.0f, -4.0f, -4.0f}, collect());
        EXPECT_EQ(along.size(), 1u);
        EXPECT_EQ(along[0], hit);
        map.nearestObjectsAlongTheRay({0.0f, 0.0f, 0.0f}, {2.0f, 2.0f, 2.0f}, collect());
        EXPECT_TRUE(along.empty());

        return true;
    }

    bool util_space_map_ray_check_result_test(const API &api) {
        using Ids = std::vector<core::SpaceMap::ObjectId>;
        core::SpaceMap map (1.0f);
        Ids along;
        const auto trace = [&](const math::vector3f &start, const math::vector3f &dir, auto &&result) {
            along.clear();
            map.nearestObjectsAlongTheRay(start, dir, [&](core::SpaceMap::ObjectId id) { along.push_back(id); return result(id); });
            return along;
        };
        const auto always = [](core::SpaceMap::ObjectId) { return true; };
        const auto never = [](core::SpaceMap::ObjectId) { return false; };

        const auto a = map.addObject({1.8f, -0.2f, -0.2f, 2.2f, 0.2f, 0.2f});
        const auto d = map.addObject({1.85f, -0.1f, -0.1f, 2.15f, 0.1f, 0.1f});
        const auto b = map.addObject({3.8f, -0.2f, -0.2f, 4.2f, 0.2f, 0.2f});
        const auto c = map.addObject({5.8f, -0.2f, -0.2f, 6.2f, 0.2f, 0.2f});
        const auto e = map.addObject({7.6f, -0.2f, -0.2f, 9.1f, 0.2f, 0.2f});
        const auto onlyB = [b](core::SpaceMap::ObjectId id) { return id == b; };

        EXPECT_TRUE(trace({0.0f, 0.0f, 0.0f}, {10.0f, 0.0f, 0.0f}, always) == Ids({a, d, e}));
        EXPECT_TRUE(trace({0.0f, 0.0f, 0.0f}, {10.0f, 0.0f, 0.0f}, never) == Ids({a, d, b, c, e}));
        EXPECT_TRUE(trace({0.0f, 0.0f, 0.0f}, {10.0f, 0.0f, 0.0f}, onlyB) == Ids({a, d, b, e}));
        EXPECT_TRUE(trace({10.0f, 0.0f, 0.0f}, {-10.0f, 0.0f, 0.0f}, always) == Ids({c, e}));
        EXPECT_TRUE(trace({2.0f, 5.0f, 0.0f}, {0.0f, -10.0f, 0.0f}, always) == Ids({a, d}));

        return true;
    }

    bool util_space_map_ray_boundary_segments_test(const API &api) {
        using Ids = std::vector<core::SpaceMap::ObjectId>;
        core::SpaceMap map (1.0f);
        std::vector<math::bound3f> boxes;
        const auto add = [&](const math::bound3f &bb) {
            boxes.push_back(bb);
            return map.addObject(bb);
        };
        const auto trace = [&](const math::vector3f &start, const math::vector3f &dir, bool stop) {
            Ids along;
            map.nearestObjectsAlongTheRay(start, dir, [&along, stop](core::SpaceMap::ObjectId id) { along.push_back(id); return stop; });
            std::sort(along.begin(), along.end());
            return along;
        };
        const auto matches = [&](const math::vector3f &start, const math::vector3f &dir, const Ids &expected) {
            Ids brute;
            for (core::SpaceMap::ObjectId i = 0; i < boxes.size(); i++) {
                if (math::intersectSegmentBBox(start, dir, boxes[i])) {
                    brute.push_back(i);
                }
            }
            return brute == expected && trace(start, dir, false) == expected;
        };

        const auto a = add({1.6f, -0.2f, -0.2f, 2.0f, 0.2f, 0.2f});
        const auto b = add({1.8f, -0.1f, -0.1f, 2.2f, 0.1f, 0.1f});
        const auto far = add({3.8f, -0.2f, -0.2f, 4.2f, 0.2f, 0.2f});
        const auto above = add({5.8f, 0.5f, -0.2f, 6.2f, 0.9f, 0.2f});
        const auto below = add({5.8f, 0.1f, -0.2f, 6.2f, 0.5f, 0.2f});
        add({7.8f, 0.55f, -0.2f, 8.2f, 0.9f, 0.2f});
        add({7.8f, 0.1f, -0.2f, 8.2f, 0.45f, 0.2f});
        const auto above1 = add({-3.0f, -1.0f, -0.5f, -1.6f, 0.4f, 0.5f});
        const auto below1 = add({-3.0f, -2.4f, -0.5f, -1.6f, -1.0f, 0.5f});
        add({-3.0f, -0.95f, -0.5f, -1.6f, 0.45f, 0.5f});

        EXPECT_TRUE(matches({2.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, Ids({a, b})));
        EXPECT_TRUE(matches({3.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, Ids()));
        EXPECT_TRUE(matches({1.7f, 0.0f, 0.0f}, {3.0f, 0.0f, 0.0f}, Ids({a, b, far})));
        EXPECT_TRUE(trace({1.7f, 0.0f, 0.0f}, {3.0f, 0.0f, 0.0f}, true) == Ids({a, b}));
        EXPECT_TRUE(matches({0.0f, 0.0f, 0.0f}, {1.6f, 0.0f, 0.0f}, Ids({a})));
        EXPECT_TRUE(matches({0.0f, 0.0f, 0.0f}, {1.59f, 0.0f, 0.0f}, Ids()));
        EXPECT_TRUE(matches({5.0f, 0.5f, 0.0f}, {4.0f, 0.0f, 0.0f}, Ids({above, below})));
        EXPECT_TRUE(matches({-4.0f, -1.0f, 0.0f}, {3.5f, 0.0f, 0.0f}, Ids({above1, below1})));

        return true;
    }

    bool util_space_map_ray_cell_size_test(const API &api) {
        const core::SpaceMap::ObjectId count = 40;
        core::SpaceMap maps[] = {core::SpaceMap(0.25f), core::SpaceMap(1.0f), core::SpaceMap(4.0f)};
        std::vector<math::bound3f> boxes (count);
        std::vector<bool> removed (count, false);
        const auto center = [](core::SpaceMap::ObjectId i) {
            return math::vector3f(float(i % 5) * 2.3f - 4.6f, float(i * 3 % 7) * 1.7f - 5.1f, float(i * 2 % 9) * 1.3f - 5.2f);
        };
        const auto place = [&](core::SpaceMap::ObjectId i, float size, bool add) {
            const math::vector3f c = center(i);
            const math::vector3f h = math::vector3f(0.5f, 0.3f, 0.4f) * size;
            boxes[i] = {c.x - h.x, c.y - h.y, c.z - h.z, c.x + h.x, c.y + h.y, c.z + h.z};
            for (auto &map : maps) {
                add ? void(map.addObject(boxes[i])) : map.moveObject(i, boxes[i]);
            }
        };
        const std::pair<math::vector3f, math::vector3f> rays[] = {
            {{-3.7f, -2.1f, -4.3f}, {12.0f, 0.0f, 0.0f}}, {{0.0f, 0.0f, 0.0f}, {-12.0f, 0.0f, 0.0f}},
            {{2.9f, 1.3f, 3.6f}, {0.0f, -12.0f, 0.0f}}, {{0.0f, 0.0f, 0.0f}, {0.0f, 12.0f, 0.0f}},
            {{-1.1f, 0.0f, -6.0f}, {0.0f, 0.0f, 12.0f}}, {{2.3f, 3.4f, 5.0f}, {0.0f, 0.0f, -12.0f}},
            {{-6.0f, -6.0f, 0.0f}, {12.0f, 12.0f, 0.0f}}, {{0.0f, 5.0f, -5.0f}, {0.0f, -10.0f, 10.0f}},
            {{4.0f, -1.3f, -4.0f}, {-8.0f, 0.0f, 8.0f}}, {{-3.7f, -2.1f, -4.3f}, {7.0f, 3.0f, 5.0f}},
            {{0.0f, 0.0f, 0.0f}, {-4.0f, 9.0f, -2.0f}}, {{2.9f, 1.3f, 3.6f}, {-3.0f, -5.0f, -11.0f}},
            {center(7), {5.0f, -2.0f, 3.0f}}, {{-3.7f, 4.1f, 0.0f}, center(12) - math::vector3f(-3.7f, 4.1f, 0.0f)},
        };
        const auto check = [&] {
            for (const auto &ray : rays) {
                std::vector<core::SpaceMap::ObjectId> expected;
                for (core::SpaceMap::ObjectId i = 0; i < count; i++) {
                    if (!removed[i] && math::intersectSegmentBBox(ray.first, ray.second, boxes[i])) {
                        expected.push_back(i);
                    }
                }
                for (const auto &map : maps) {
                    std::vector<core::SpaceMap::ObjectId> along;
                    map.nearestObjectsAlongTheRay(ray.first, ray.second, [&along](core::SpaceMap::ObjectId id) { along.push_back(id); return false; });
                    std::sort(along.begin(), along.end());
                    if (along != expected) {
                        api.platform->logMsg("[CHECK FAILED] ray %d, map %d", int(&ray - rays), int(&map - maps));
                        return false;
                    }
                }
            }
            return true;
        };

        for (core::SpaceMap::ObjectId i = 0; i < count; i++) {
            place(i, 0.1f + float(i % 8) * 0.84f, true);
        }
        EXPECT_TRUE(check());

        for (core::SpaceMap::ObjectId i = 0; i < 8; i++) {
            place(i, 6.0f - float(i % 8) * 0.84f, false);
        }
        for (const core::SpaceMap::ObjectId i : {9u, 21u, 33u}) {
            removed[i] = true;
            for (auto &map : maps) {
                map.removeObject(i);
            }
        }
        EXPECT_TRUE(check());

        for (core::SpaceMap::ObjectId i = 0; i < 8; i++) {
            place(i, 0.1f + float(i % 8) * 0.84f, false);
        }
        EXPECT_TRUE(check());

        return true;
    }

    bool util_space_map_ray_elongated_and_far_boxes_test(const API &api) {
        using Ids = std::vector<core::SpaceMap::ObjectId>;
        const std::pair<math::vector3f, int> layout[] = {
            {{0.5f, 0.0f, 0.0f}, 1}, {{3.0f, 2.0f, 2.5f}, 1}, {{-2.0f, 1.0f, 0.5f}, 2}, {{5.5f, -2.5f, -2.0f}, 2},
        };
        const math::vector3f offsets[] = {{0.0f, 0.0f, 0.0f}, {2000.0f, -3000.0f, 1500.0f}, {-1500.0f, 500.0f, -2500.0f}};

        for (const math::vector3f &offset : offsets) {
            core::SpaceMap maps[] = {core::SpaceMap(0.25f), core::SpaceMap(1.0f), core::SpaceMap(4.0f)};
            std::vector<math::bound3f> boxes;
            for (const auto &[center, axis] : layout) {
                math::vector3f h = {0.1f, 0.1f, 0.1f};
                h.flat[axis] = 3.0f;
                const math::vector3f c = center + offset;
                boxes.push_back({c.x - h.x, c.y - h.y, c.z - h.z, c.x + h.x, c.y + h.y, c.z + h.z});
                for (auto &map : maps) {
                    map.addObject(boxes.back());
                }
            }
            const auto matches = [&](const math::vector3f &start, const Ids &expected) {
                const math::vector3f dir = {20.0f, 0.0f, 0.0f};
                Ids brute;
                for (core::SpaceMap::ObjectId i = 0; i < boxes.size(); i++) {
                    if (math::intersectSegmentBBox(start, dir, boxes[i])) {
                        brute.push_back(i);
                    }
                }
                bool result = brute == expected;
                for (const auto &map : maps) {
                    Ids along;
                    map.nearestObjectsAlongTheRay(start, dir, [&along](core::SpaceMap::ObjectId id) { along.push_back(id); return false; });
                    std::sort(along.begin(), along.end());
                    result = result && along == expected;
                }
                if (!result) {
                    api.platform->logMsg("[CHECK FAILED] offset %d, ray (%f, %f, %f)", int(&offset - offsets), start.x, start.y, start.z);
                }
                return result;
            };

            for (core::SpaceMap::ObjectId i = 0; i < boxes.size(); i++) {
                for (const float side : {-1.0f, 1.0f}) {
                    math::vector3f start = layout[i].first + offset;
                    start.x -= 10.0f;
                    start.flat[layout[i].second] += side * 2.8f;
                    EXPECT_TRUE(matches(start, Ids({i})));
                    start.flat[layout[i].second] += side * 0.3f;
                    EXPECT_TRUE(matches(start, Ids()));
                }
            }
        }

        return true;
    }

    bool util_space_map_ray_growing_box_test(const API &api) {
        using Ids = std::vector<core::SpaceMap::ObjectId>;
        const auto tall = [](float height) {
            return math::bound3f{0.4f, -0.5f * height, -0.1f, 0.6f, 0.5f * height, 0.1f};
        };

        for (const float cellSize : {0.25f, 1.0f, 4.0f}) {
            core::SpaceMap map (cellSize);
            const auto trace = [&map](float y) {
                Ids along;
                map.nearestObjectsAlongTheRay({-10.0f, y, 0.0f}, {20.0f, 0.0f, 0.0f}, [&along](core::SpaceMap::ObjectId id) { along.push_back(id); return true; });
                return along;
            };

            const auto id = map.addObject(tall(0.5f));
            EXPECT_TRUE(trace(0.0f) == Ids({id}));
            EXPECT_TRUE(trace(5.0f).empty());
            map.moveObject(id, tall(12.0f));
            EXPECT_TRUE(trace(0.0f) == Ids({id}));
            EXPECT_TRUE(trace(5.0f) == Ids({id}));
            map.moveObject(id, tall(0.5f));
            EXPECT_TRUE(trace(0.0f) == Ids({id}));
            EXPECT_TRUE(trace(5.0f).empty());
        }

        return true;
    }

    bool util_random_source_test(const API &api) {
        util::RandomSource a (42, 7), b (42, 7), otherSeed (43, 7), otherSeq (42, 8);
        int seedDiffs = 0, seqDiffs = 0;

        for (int i = 0; i < 100; i++) {
            const std::uint32_t value = a.getNextRandom();
            EXPECT_EQ(value, b.getNextRandom());
            seedDiffs += value != otherSeed.getNextRandom();
            seqDiffs += value != otherSeq.getNextRandom();
        }
        EXPECT_LT(90, seedDiffs);
        EXPECT_LT(90, seqDiffs);

        float min = 1.0f, max = -1.0f;
        for (int i = 0; i < 10000; i++) {
            const float value = a.getNextRandomF();
            min = std::min(min, value);
            max = std::max(max, value);
        }
        EXPECT_FALSE(min < -1.0f);
        EXPECT_FALSE(max > 1.0f);
        EXPECT_LT(min, -0.99f);
        EXPECT_LT(0.99f, max);

        util::GaussRandomSource ga (42, 7), gb (42, 7), gc (43, 7);
        const int count = 10000;
        int gaussDiffs = 0, within1 = 0, within2 = 0, within3 = 0;
        float sum = 0.0f, sumSq = 0.0f;

        for (int i = 0; i < count; i++) {
            const float value = ga.getNextRandomF();
            EXPECT_TRUE(std::isfinite(value));
            EXPECT_EQ_F(value, gb.getNextRandomF());
            gaussDiffs += value != gc.getNextRandomF();
            sum += value;
            sumSq += value * value;
            within1 += std::abs(value) < 1.0f;
            within2 += std::abs(value) < 2.0f;
            within3 += std::abs(value) < 3.0f;
        }
        EXPECT_LT(9000, gaussDiffs);
        EXPECT_LT(std::abs(sum / count), 0.05f);
        EXPECT_LT(std::abs(sumSq / count - 1.0f), 0.05f);
        EXPECT_LT(std::abs(float(within1) / count - 0.6827f), 0.02f);
        EXPECT_LT(std::abs(float(within2) / count - 0.9545f), 0.01f);
        EXPECT_LT(std::abs(float(within3) / count - 0.9973f), 0.005f);

        return true;
    }

    bool util_random_source_default_and_distribution_test(const API &api) {
        util::RandomSource da, db;
        EXPECT_EQ(da.getNextRandom(), 0u);
        EXPECT_EQ(da.getNextRandom(), 0u);
        EXPECT_EQ(db.getNextRandom(), 0u);
        EXPECT_EQ(db.getNextRandom(), 0u);
        std::uint32_t prev = 0;
        for (int i = 0; i < 100; i++) {
            const std::uint32_t value = da.getNextRandom();
            EXPECT_EQ(value, db.getNextRandom());
            EXPECT_NOT_EQ(value, 0u);
            EXPECT_NOT_EQ(value, prev);
            prev = value;
        }

        util::GaussRandomSource dg;
        const float first = dg.getNextRandomF();
        EXPECT_TRUE(std::isfinite(first));
        EXPECT_LT(std::abs(first - std::sqrt(-2.0f * std::log(std::numeric_limits<float>::min()))), 1e-3f);
        for (int i = 0; i < 1000; i++) {
            EXPECT_TRUE(std::isfinite(dg.getNextRandomF()));
        }

        const int count = 100000;
        util::RandomSource rnd (11, 3);
        int buckets[20] = {};
        int bits[32] = {};
        double sum = 0.0;
        for (int i = 0; i < count; i++) {
            const float value = rnd.getNextRandomF();
            sum += value;
            buckets[std::min(int((value + 1.0f) * 10.0f), 19)]++;
        }
        for (int i = 0; i < count; i++) {
            const std::uint32_t value = rnd.getNextRandom();
            for (int b = 0; b < 32; b++) {
                bits[b] += (value >> b) & 1u;
            }
        }
        EXPECT_LT(std::abs(sum / count), 0.01);
        for (int b = 0; b < 20; b++) {
            EXPECT_LT(std::abs(float(buckets[b]) / count - 0.05f), 0.005f);
        }
        for (int b = 0; b < 32; b++) {
            EXPECT_LT(std::abs(float(bits[b]) / count - 0.5f), 0.01f);
        }

        util::GaussRandomSource gauss (11, 3);
        int negative = 0, below = 0, above = 0;
        for (int i = 0; i < count; i++) {
            const float value = gauss.getNextRandomF();
            negative += value < 0.0f;
            below += value < -1.0f;
            above += value > 1.0f;
        }
        EXPECT_LT(std::abs(float(negative) / count - 0.5f), 0.01f);
        EXPECT_LT(std::abs(float(below) / count - 0.1587f), 0.01f);
        EXPECT_LT(std::abs(float(above) / count - 0.1587f), 0.01f);

        return true;
    }

    bool util_cleanup_unused_test(const API &api) {
        std::vector<std::shared_ptr<int>> emptyVector;
        std::list<std::shared_ptr<int>> emptyList;
        util::cleanupUnused(emptyVector);
        util::cleanupUnused(emptyList);
        EXPECT_TRUE(emptyVector.empty());
        EXPECT_TRUE(emptyList.empty());

        auto held1 = std::make_shared<int>(1);
        auto held2 = std::make_shared<int>(2);

        std::vector<std::shared_ptr<int>> v = {std::make_shared<int>(0), held1, std::make_shared<int>(3), held2, std::make_shared<int>(4)};
        util::cleanupUnused(v);
        EXPECT_EQ(v.size(), 2);
        EXPECT_EQ(std::count(v.begin(), v.end(), held1), 1);
        EXPECT_EQ(std::count(v.begin(), v.end(), held2), 1);

        std::list<std::shared_ptr<int>> l = {held1, std::make_shared<int>(0), std::make_shared<int>(3), held2, std::make_shared<int>(4)};
        util::cleanupUnused(l);
        EXPECT_EQ(l.size(), 2);
        EXPECT_EQ(l.front(), held1);
        EXPECT_EQ(l.back(), held2);

        held1.reset();
        v.clear();
        util::cleanupUnused(l);
        EXPECT_EQ(l.size(), 1);
        EXPECT_EQ(l.front(), held2);

        held2.reset();
        util::cleanupUnused(l);
        EXPECT_TRUE(l.empty());

        return true;
    }

    bool util_cleanup_unused_on_remove_test(const API &api) {
        auto held1 = std::make_shared<int>(1);
        auto held2 = std::make_shared<int>(2);
        std::vector<int> removed;
        std::vector<std::size_t> sizes;

        std::vector<std::shared_ptr<int>> v = {std::make_shared<int>(0), held1, std::make_shared<int>(3), held2, std::make_shared<int>(4)};
        util::cleanupUnused(v, [&](std::shared_ptr<int> &e) {
            sizes.push_back(v.size());
            removed.push_back(*e);
        });
        std::sort(removed.begin(), removed.end());
        EXPECT_EQ(removed, std::vector<int>({0, 3, 4}));
        EXPECT_EQ(sizes, std::vector<std::size_t>({5, 4, 3}));
        EXPECT_EQ(v.size(), 2);

        removed.clear();
        sizes.clear();
        std::list<std::shared_ptr<int>> l = {held1, std::make_shared<int>(5), std::make_shared<int>(6), held2, std::make_shared<int>(7)};
        util::cleanupUnused(l, [&](std::shared_ptr<int> &e) {
            sizes.push_back(l.size());
            removed.push_back(*e);
        });
        EXPECT_EQ(removed, std::vector<int>({5, 6, 7}));
        EXPECT_EQ(sizes, std::vector<std::size_t>({5, 4, 3}));
        EXPECT_EQ(l.size(), 2);

        removed.clear();
        util::cleanupUnused(l, [&](std::shared_ptr<int> &e) { removed.push_back(*e); });
        EXPECT_TRUE(removed.empty());

        held1.reset();
        v.clear();
        util::cleanupUnused(l, [&](std::shared_ptr<int> &e) { removed.push_back(*e); });
        EXPECT_EQ(removed, std::vector<int>({1}));
        EXPECT_EQ(l.front(), held2);

        return true;
    }

    bool util_write_tga_test(const API &api) {
        const std::size_t width = 300;
        const std::size_t height = 2;
        std::vector<std::uint8_t> rgba(width * height * 4);
        for (std::size_t i = 0; i < rgba.size(); i++) {
            rgba[i] = std::uint8_t(i * 7 + 3);
        }

        auto [tga, size] = util::writeTGA(rgba.data(), width, height);
        EXPECT_EQ(size, 18 + width * height * 4);

        const std::uint8_t *header = tga.get();
        EXPECT_EQ(header[2], 2);
        EXPECT_EQ(header[12] | (header[13] << 8), width);
        EXPECT_EQ(header[14] | (header[15] << 8), height);
        EXPECT_EQ(header[16], 32);
        EXPECT_EQ(header[17], 0x20);

        const std::uint8_t *pixels = tga.get() + 18;
        for (std::size_t i = 0; i < width * height; i++) {
            EXPECT_EQ(pixels[i * 4 + 0], rgba[i * 4 + 2]);
            EXPECT_EQ(pixels[i * 4 + 1], rgba[i * 4 + 1]);
            EXPECT_EQ(pixels[i * 4 + 2], rgba[i * 4 + 0]);
            EXPECT_EQ(pixels[i * 4 + 3], rgba[i * 4 + 3]);
        }

        return true;
    }
}


namespace test {
    void registerUtilTests(TestRunner& runner) {
        REGISTER_UNIT_TEST(util_callback_test);
        REGISTER_UNIT_TEST(util_callback_arguments_test);
        REGISTER_UNIT_TEST(util_callback_rearm_test);
        REGISTER_UNIT_TEST(util_signal_test);
        REGISTER_UNIT_TEST(util_strstream_atoi_atof_test);
        REGISTER_UNIT_TEST(util_strstream_char_reading_test);
        REGISTER_UNIT_TEST(util_strstream_extraction_test);
        REGISTER_UNIT_TEST(util_strstream_extraction_errors_test);
        REGISTER_UNIT_TEST(util_strstream_helpers_test);
        REGISTER_UNIT_TEST(util_strstream_helpers_errors_test);
        REGISTER_UNIT_TEST(util_strstream_number_writing_test);
        REGISTER_UNIT_TEST(util_description_set_get_test);
        REGISTER_UNIT_TEST(util_description_default_values_test);
        REGISTER_UNIT_TEST(util_description_parse_test);
        REGISTER_UNIT_TEST(util_description_parse_layout_test);
        REGISTER_UNIT_TEST(util_description_parse_values_test);
        REGISTER_UNIT_TEST(util_description_serialize_test);
        REGISTER_UNIT_TEST(util_description_serialize_text_test);
        REGISTER_UNIT_TEST(util_description_serialize_mixed_types_test);
        REGISTER_UNIT_TEST(util_description_mixed_type_name_accessors_test);
        REGISTER_UNIT_TEST(util_description_serialize_repeated_blocks_test);
        REGISTER_UNIT_TEST(util_description_collections_test);
        REGISTER_UNIT_TEST(util_description_typed_arrays_parse_test);
        REGISTER_UNIT_TEST(util_description_typed_arrays_serialize_test);
        REGISTER_UNIT_TEST(util_easing_test);
        REGISTER_UNIT_TEST(util_easing_formulas_test);
        REGISTER_UNIT_TEST(util_easing_reverse_test);
        REGISTER_UNIT_TEST(util_easing_reached_callbacks_test);
        REGISTER_UNIT_TEST(util_space_map_pairing_test);
        REGISTER_UNIT_TEST(util_space_map_levels_test);
        REGISTER_UNIT_TEST(util_space_map_move_remove_test);
        REGISTER_UNIT_TEST(util_space_map_neighbor_cells_test);
        REGISTER_UNIT_TEST(util_space_map_objects_in_radius_test);
        REGISTER_UNIT_TEST(util_space_map_objects_in_radius_changes_test);
        REGISTER_UNIT_TEST(util_space_map_cell_bookkeeping_test);
        REGISTER_UNIT_TEST(util_space_map_id_reuse_test);
        REGISTER_UNIT_TEST(util_space_map_huge_radius_test);
        REGISTER_UNIT_TEST(util_space_map_cell_size_test);
        REGISTER_UNIT_TEST(util_space_map_xz_brute_force_test);
        REGISTER_UNIT_TEST(util_space_map_ray_test);
        REGISTER_UNIT_TEST(util_space_map_diagonal_ray_test);
        REGISTER_UNIT_TEST(util_space_map_ray_check_result_test);
        REGISTER_UNIT_TEST(util_space_map_ray_boundary_segments_test);
        REGISTER_UNIT_TEST(util_space_map_ray_cell_size_test);
        REGISTER_UNIT_TEST(util_space_map_ray_elongated_and_far_boxes_test);
        REGISTER_UNIT_TEST(util_space_map_ray_growing_box_test);
        REGISTER_UNIT_TEST(util_random_source_test);
        REGISTER_UNIT_TEST(util_random_source_default_and_distribution_test);
        REGISTER_UNIT_TEST(util_cleanup_unused_test);
        REGISTER_UNIT_TEST(util_cleanup_unused_on_remove_test);
        REGISTER_UNIT_TEST(util_write_tga_test);
    }
}
