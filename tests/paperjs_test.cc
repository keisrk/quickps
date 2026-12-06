#include <gtest/gtest.h>
#include <quickjs.h>

#include "libquickps/canvas/facade.h"
#include "paperjs/paper.h"

namespace {

class PaperJsTest : public ::testing::Test {
 protected:
  void SetUp() override {
    rt_ = JS_NewRuntime();
#if defined(__SANITIZE_ADDRESS__)
    JS_SetMaxStackSize(rt_, 0);
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
    JS_SetMaxStackSize(rt_, 0);
#else
    JS_SetMaxStackSize(rt_, 2u * 1024u * 1024u);
#endif
#else
    JS_SetMaxStackSize(rt_, 2u * 1024u * 1024u);
#endif
    ctx_ = JS_NewContext(rt_);
    qps_register_canvas_module(ctx_);
  }
  void TearDown() override {
    JS_FreeContext(ctx_);
    JS_FreeRuntime(rt_);
  }
  JSRuntime* rt_ = nullptr;
  JSContext* ctx_ = nullptr;
};

TEST_F(PaperJsTest, PaperJsGetByteCode) {
  size_t len = 0;
  const uint8_t* buf = qps::GetPaperBytecode(&len);
  EXPECT_NE(buf, nullptr);
  EXPECT_GT(len, 0U);
}

TEST_F(PaperJsTest, LoadByteCode) {
  size_t len = 0;
  const uint8_t* buf = qps::GetPaperBytecode(&len);
  JSValue mod = JS_ReadObject(ctx_, buf, len, JS_READ_OBJ_BYTECODE);
  ASSERT_FALSE(JS_IsException(mod));
  EXPECT_EQ(JS_VALUE_GET_TAG(mod), JS_TAG_MODULE);
  ASSERT_EQ(JS_ResolveModule(ctx_, mod), 0);

  auto* m = static_cast<JSModuleDef*>(JS_VALUE_GET_PTR(mod));
  ASSERT_NE(m, nullptr);
  JSAtom name_atom = JS_GetModuleName(ctx_, m);
  const char* name = JS_AtomToCString(ctx_, name_atom);
  EXPECT_STREQ(name, "paper-full.js");
  JS_FreeCString(ctx_, name);
  JS_FreeAtom(ctx_, name_atom);

  JSValue eval_ret = JS_EvalFunction(ctx_, mod);
  EXPECT_FALSE(JS_IsException(eval_ret));
  EXPECT_EQ(JS_VALUE_GET_TAG(eval_ret), JS_TAG_OBJECT);
  JS_FreeValue(ctx_, eval_ret);
}

TEST_F(PaperJsTest, PaperScopeAndPaperScript) {
  size_t len = 0;
  const uint8_t* buf = qps::GetPaperBytecode(&len);
  JSValue mod = JS_ReadObject(ctx_, buf, len, JS_READ_OBJ_BYTECODE);
  ASSERT_EQ(JS_ResolveModule(ctx_, mod), 0);
  auto* m = static_cast<JSModuleDef*>(JS_VALUE_GET_PTR(mod));
  JSValue eval_ret = JS_EvalFunction(ctx_, mod);
  ASSERT_FALSE(JS_IsException(eval_ret));
  JS_FreeValue(ctx_, eval_ret);

  JSValue ns = JS_GetModuleNamespace(ctx_, m);
  JSValue paper = JS_GetPropertyStr(ctx_, ns, "default");
  JSValue scope = JS_GetPropertyStr(ctx_, paper, "PaperScope");
  JSValue inject = JS_GetPropertyStr(ctx_, scope, "inject");
  EXPECT_TRUE(JS_IsFunction(ctx_, inject));

  JSValue inst = JS_CallConstructor(ctx_, scope, 0, nullptr);
  ASSERT_FALSE(JS_IsException(inst));
  JSValue setup = JS_GetPropertyStr(ctx_, inst, "setup");
  EXPECT_TRUE(JS_IsFunction(ctx_, setup));

  JSValue ps = JS_GetPropertyStr(ctx_, paper, "PaperScript");
  JSValue compile = JS_GetPropertyStr(ctx_, ps, "compile");
  JSValue execute = JS_GetPropertyStr(ctx_, ps, "execute");
  EXPECT_TRUE(JS_IsFunction(ctx_, compile));
  EXPECT_TRUE(JS_IsFunction(ctx_, execute));

  JS_FreeValue(ctx_, execute);
  JS_FreeValue(ctx_, compile);
  JS_FreeValue(ctx_, ps);
  JS_FreeValue(ctx_, setup);
  JS_FreeValue(ctx_, inst);
  JS_FreeValue(ctx_, inject);
  JS_FreeValue(ctx_, scope);
  JS_FreeValue(ctx_, paper);
  JS_FreeValue(ctx_, ns);
}

}  // namespace
