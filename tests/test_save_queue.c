/* B24: the meta save queue between the main loop and the save thread (core/save_queue.h) */
#include <string.h>
#include "test.h"
#include "core/save_queue.h"

TEST(save_queue_runs_one_save_through_its_states) {
    SaveQueue q;
    save_queue_init(&q);
    EXPECT(save_queue_idle(&q));
    EXPECT(!save_queue_take(&q));                       /* nothing to write yet */
    MetaState m;
    memset(&m, 0, sizeof(m));
    m.runs = 7;
    EXPECT(save_queue_offer(&q, &m));
    EXPECT(!save_queue_idle(&q));
    int r = 0;
    EXPECT(!save_queue_collect(&q, &r));                /* not written yet */
    EXPECT(save_queue_take(&q));
    EXPECT(!save_queue_take(&q));                       /* taken once */
    EXPECT_EQ(q.snap.runs, 7u);
    save_queue_finish(&q, 144);
    EXPECT(save_queue_collect(&q, &r));
    EXPECT_EQ(r, 144);
    EXPECT(save_queue_idle(&q));
    EXPECT(!save_queue_collect(&q, &r));                /* collected once */
}

TEST(save_queue_refuses_a_second_save_while_one_is_under_way) {
    SaveQueue q;
    save_queue_init(&q);
    MetaState a, b;
    memset(&a, 0, sizeof(a));
    memset(&b, 0, sizeof(b));
    a.runs = 1; b.runs = 2;
    EXPECT(save_queue_offer(&q, &a));
    EXPECT(!save_queue_offer(&q, &b));                  /* queued: refused, the caller stays dirty */
    EXPECT(save_queue_take(&q));
    EXPECT(!save_queue_offer(&q, &b));                  /* writing: refused */
    save_queue_finish(&q, -1);
    EXPECT(!save_queue_offer(&q, &b));                  /* done but not collected: refused */
    int r = 0;
    EXPECT(save_queue_collect(&q, &r));
    EXPECT_EQ(r, -1);
    EXPECT(save_queue_offer(&q, &b));                   /* now the newest state goes out */
    EXPECT(save_queue_take(&q));
    EXPECT_EQ(q.snap.runs, 2u);
}

TEST(save_queue_writes_a_copy_not_the_live_state) {
    SaveQueue q;
    save_queue_init(&q);
    MetaState m;
    memset(&m, 0, sizeof(m));
    m.runs = 3;
    m.city.day = 5;
    EXPECT(save_queue_offer(&q, &m));
    m.runs = 99;                                        /* the game goes on while the thread writes */
    m.city.day = 6;
    EXPECT(save_queue_take(&q));
    EXPECT_EQ(q.snap.runs, 3u);
    EXPECT_EQ(q.snap.city.day, 5);
}
