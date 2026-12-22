#if (defined(TDECK_PLUS) && SQW_CHAT_FONTS) || defined(SQW_CHAT_TEXT_TEST)
#ifndef SQW_CHAT_EMOJI_FONT_PATH
#define SQW_CHAT_EMOJI_FONT_PATH "assets/chat-emoji/emoji-chat-glyphs.bin"
#endif
#ifdef __APPLE__
#define EMOJI_FONT_BEGIN _sqw_emoji_chat_font_start
#define EMOJI_FONT_END _sqw_emoji_chat_font_end
    .section __TEXT,__const
#else
#define EMOJI_FONT_BEGIN sqw_emoji_chat_font_start
#define EMOJI_FONT_END sqw_emoji_chat_font_end
    .section .rodata.emoji_chat_font,"a",@progbits
#endif
    .balign 4
    .global EMOJI_FONT_BEGIN
    .global EMOJI_FONT_END
EMOJI_FONT_BEGIN:
    .incbin SQW_CHAT_EMOJI_FONT_PATH
EMOJI_FONT_END:
#endif

#if defined(SQW_CHAT_TEXT_TEST) && defined(__ELF__)
    .section .note.GNU-stack,"",@progbits
#endif
