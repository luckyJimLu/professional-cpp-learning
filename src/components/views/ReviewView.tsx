import {
  latestNextSummary,
  lessons,
  nextPlannedDay,
  repoCompletedDay,
} from "../../lib/course";
import { PageHeader } from "../common/PageHeader";
import { Card } from "@/components/ui/card";
import { Button } from "@/components/ui/button";

export function ReviewView({
  isDayComplete,
  weakPoints,
  removeWeakPoint,
}: {
  isDayComplete: (day: number) => boolean;
  weakPoints: string[];
  removeWeakPoint: (value: string) => void;
}) {
  const completed = lessons.filter((lesson) => isDayComplete(lesson.day));
  const completedDay = Math.max(
    repoCompletedDay(),
    ...completed.map((lesson) => lesson.day),
  );
  const currentChapter = Math.max(
    ...completed.map((lesson) => lesson.chapter ?? 0),
    0,
  );
  const reviews = lessons.filter(
    (lesson) => lesson.day % 7 === 0 || /review|复盘/i.test(lesson.title),
  );
  return (
    <div className="review-page">
      <PageHeader
        title="复盘"
        description="回顾待复习知识点与每周检查点。"
      />
      <section className="review-points" aria-labelledby="review-points-title">
        <div className="section-title-row">
          <h2 id="review-points-title">待复习</h2>
          <span>{weakPoints.length} 项</span>
        </div>
        {weakPoints.length === 0 ? (
          <div className="product-empty">
            <strong>暂无待复习项</strong>
            <p>阅读时点击「稍后复习」即可加入。</p>
            <a className="ghost-button" href="?view=lessons">
              浏览课程 →
            </a>
          </div>
        ) : (
          <div className="review-point-list">
            {weakPoints.map((point) => {
              const day = /Day (\d+)/.exec(point)?.[1];
              return (
                <div key={point}>
                  <div>
                    <strong>{point}</strong>
                    {day && (
                      <a href={`?view=lesson&day=${day}`}>打开 →</a>
                    )}
                  </div>
                  <Button
                    variant="outline"
                    size="sm"
                    className="ghost-button min-h-[44px] sm:min-h-0"
                    type="button"
                    onClick={() => removeWeakPoint(point)}
                    aria-label={`移出复习清单：${point}`}
                  >
                    移除
                  </Button>
                </div>
              );
            })}
          </div>
        )}
      </section>
      <section className="review-overview" aria-label="学习记录概览">
        <div>
          <span>学习进度</span>
          <strong>Day {completedDay}</strong>
          <small>共 {lessons.length} 节</small>
        </div>
        <div>
          <span>当前主线</span>
          <strong>第 {currentChapter || 1} 章</strong>
          <small>{latestNextSummary() ?? `待学 Day ${nextPlannedDay}`}</small>
        </div>
        <div>
          <span>待复习</span>
          <strong>{weakPoints.length} 项</strong>
        </div>
      </section>
      <section
        className="review-checkpoints"
        aria-labelledby="review-checkpoints-title"
      >
        <div className="section-title-row">
          <h2 id="review-checkpoints-title">周复盘检查点</h2>
          <span>{reviews.length} 个</span>
        </div>
        <div className="review-checkpoint-grid">
          {reviews.map((lesson) => (
            <Card
              asChild
              key={lesson.day}
              className="review-checkpoint hover:border-primary hover:bg-secondary/40 transition-colors"
            >
              <a
                href={`?view=lesson&day=${lesson.day}`}
              >
                <span className="mono">
                  DAY {String(lesson.day).padStart(3, "0")}
                </span>
                <h3>{lesson.title}</h3>
                <p>
                  {lesson.summary ??
                    lesson.nextSummary ??
                    "回顾接口契约、生命周期与资源边界。"}
                </p>
                <span className="review-checkpoint-footer">
                  <span>
                    {isDayComplete(lesson.day) ? "已学" : "待复盘"}
                  </span>
                  <strong>打开 →</strong>
                </span>
              </a>
            </Card>
          ))}
        </div>
      </section>
    </div>
  );
}
